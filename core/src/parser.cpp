#include <boost/math/constants/constants.hpp>
#include <initializer_list>
#include <thickmarks/engine.hpp>
#include <thickmarks/sheet.hpp>
namespace thickmarks {
namespace {
using I = Instruction;
using T = Token;
Error error(const T& t, std::string msg) {
    return {t.offset, t.length, std::move(msg)};
}
bool follows(std::string_view larger, std::string_view smaller) {
    static const std::initializer_list<std::string_view> groups[] = {
        {"ft", "in"},
        {"km", "m", "cm", "mm"},
        {"lb", "oz"},
        {"kg", "g", "mg"},
        {"wk", "d", "h", "min", "s", "ms"},
        {"L", "dL", "cL", "mL"},
        {"gal", "qt", "pt", "cup", "floz", "tbsp", "tsp"}};
    for (auto group : groups) {
        bool found = false;
        for (auto id : group) {
            if (id == smaller)
                return found;
            if (id == larger)
                found = true;
        }
    }
    return false;
}
class Parser {
    const std::vector<T>& tokens;
    size_t index = 0;
    Program program;
    const T& peek(size_t n = 0) const {
        return tokens[std::min(index + n, tokens.size() - 1)];
    }
    T take() {
        return tokens.at(index++);
    }
    bool accept(std::string_view s) {
        if (peek().text != s)
            return false;
        ++index;
        return true;
    }
    void require(std::string_view s) {
        if (!accept(s))
            throw error(peek(), "Expected '" + std::string(s) + "'");
    }
    bool integer(size_t n) const {
        return peek(n).kind == T::Num &&
               peek(n).text.find_first_not_of("0123456789") == std::string::npos;
    }
    bool startsUnit(size_t ahead = 0) const {
        const auto& name = peek(ahead).text;
        return unit(name) && !(name == "min" && peek(ahead + 1).text == "(");
    }
    bool perOperator() const {
        return peek().text == "per" &&
               (startsUnit(1) || peek(1).kind == T::Num || peek(1).kind == T::Vulgar);
    }
    bool implicitProduct() const {
        return peek().text == "(" ||
               (peek().kind == T::Name && peek().text != "to" && !perOperator());
    }
    Number fractionDenominator() {
        auto token = take();
        auto d = Number::literal(token.text);
        if (!d.compare(0))
            throw error(token, "Division by zero");
        return d;
    }
    Number amount(bool allowUnit = true) {
        if (peek().kind == T::Vulgar)
            return Rational(take().text);
        if (peek().kind != T::Num)
            throw error(peek(), "Expected a number");
        bool whole = integer(0);
        Number first = Number::literal(take().text);
        if (whole && peek().kind == T::Vulgar)
            return first + Number(Rational(take().text));
        if (whole && integer(0) && peek(1).text == "/" && integer(2)) {
            auto n = Number::literal(take().text);
            take();
            auto d = fractionDenominator();
            if (n.compare(d) >= 0)
                throw error(tokens[index - 3], "Expected a proper mixed fraction");
            return first + n / d;
        }
        if (allowUnit && peek().text == "/" && peek(1).kind == T::Num && startsUnit(2)) {
            take();
            return first / fractionDenominator();
        }
        return first;
    }
    Quantity measure() {
        auto u = unit(peek().text);
        if (!u)
            throw error(peek(), "Expected a known unit");
        take();
        Quantity q{u->factor, u->dim, u->id};
        if (accept("^2"))
            return q.power(2);
        if (accept("^3"))
            return q.power(3);
        if (accept("^")) {
            int sign = accept("-") ? -1 : 1;
            if (!integer(0) || peek().text.size() > 4)
                throw error(peek(), "Expected an integer unit power");
            q = q.power(sign * std::stoi(take().text));
        }
        return q;
    }
    void prefix(int depth) {
        auto t = peek();
        if (accept("-") || accept("+")) {
            expression(30, depth + 1);
            if (t.text == "-") {
                t.text = "negate";
                program.push_back({I::Call, t, 1});
            }
            return;
        }
        if (accept("(")) {
            expression(0, depth + 1);
            require(")");
            return;
        }
        if (t.kind == T::Num || t.kind == T::Vulgar || t.text == "$") {
            bool money = accept("$");
            Quantity q{amount(!money)};
            if (money)
                q = q.product({1, unit("USD")->dim, "USD"});
            else if (startsUnit()) {
                auto u = measure();
                q = q.product(u);
                // Read a whole mixed measurement before applying its sign or multiplying.
                while (peek().kind == T::Num || peek().kind == T::Vulgar) {
                    auto part = amount();
                    if (!startsUnit() || !follows(u.preferred, unit(peek().text)->id))
                        throw error(peek(), "Expected a smaller unit from the same system");
                    u = measure();
                    q = q.sum(Quantity{part}.product(u));
                    if (u.preferred == "in")
                        q.preferred = "ft-in";
                }
            }
            program.push_back({I::Push, t, 0, q});
            return;
        }
        if (t.kind != T::Name || t.text == "to")
            throw error(t, "Expected a number, variable or '('");
        if (startsUnit()) {
            auto q = measure();
            program.push_back({I::Push, t, 0, q});
            return;
        }
        take();
        if (auto f = peek().text == "(" ? function(t.text) : nullptr) {
            take();
            t.text = f->name;
            auto separator = [&] { return accept(",") || accept(";"); };
            if (t.text == "counter_total" || t.text == "counter_remaining") {
                // Retain a real Load so moves, aliases and dependency tracking
                // use the argument's original source span.
                auto ref = peek();
                if (ref.kind != T::Name || peek(1).text != ")")
                    throw error(ref, "Expected one counter cell reference");
                take();
                ref.kind = t.text == "counter_total" ? T::CounterTotal : T::CounterRemaining;
                program.push_back({I::Load, ref});
            } else if (t.text == "if") {
                expression(0, depth + 1);
                if (!separator())
                    throw error(peek(), "Expected separator");
                conditional(t, depth, false);
            } else if (t.text == "iferror") {
                auto start = program.size();
                program.push_back({I::Guard, t});
                expression(0, depth + 1);
                if (!separator())
                    throw error(peek(), "Expected fallback");
                auto skip = program.size();
                program.push_back({I::Success, t});
                program[start].target = program.size();
                expression(0, depth + 1);
                program[skip].target = program.size();
            } else {
                if (f->aggregate)
                    program.push_back({I::Begin, t});
                int count = 0;
                do {
                    auto at = program.size();
                    expression(0, depth + 1);
                    if (f->aggregate && program.size() == at + 1 &&
                        program.back().code == I::Load && program.back().token.kind == T::Name) {
                        auto& load = program.back();
                        if (accept(":")) {
                            auto last = take();
                            if (!address(last.text) ||
                                !address(load.token.text.substr(load.token.text.rfind('.') + 1)))
                                throw error(last, "Expected address range");
                            load.token.text += ":" + last.text;
                            load.token.length = last.offset + last.length - load.token.offset;
                        }
                        load.code = I::Gather;
                        load.target = t.text == "counta";
                    }
                    ++count;
                } while (separator());
                if (count < f->minimum || count > f->maximum)
                    throw error(t, "Wrong number of arguments");
                program.push_back(
                    {f->aggregate ? I::Aggregate : I::Call, t, f->aggregate ? 0 : count});
            }
            require(")");
        } else if (t.text == "TRUE" || t.text == "FALSE") {
            program.push_back({I::Push, t, 0, {int(t.text == "TRUE")}});
        } else if (peek().text == "(" &&
                   (t.text == "COUNTIF" || t.text == "SUMIF" || t.text == "XLOOKUP" ||
                    t.text == "INDEX" || t.text == "MATCH" || t.text == "CONCAT" ||
                    t.text == "TRIM" || t.text == "LEFT" || t.text == "RIGHT" ||
                    t.text == "BOARD_FEET" || t.text == "CUT_COUNT" || t.text == "EQUAL_SPACING")) {
            throw error(t, "#UNSUPPORTED! " + t.text);
        } else if (t.text == "pi" || t.text == "e") {
            using namespace boost::math::constants;
            program.push_back(
                {I::Push, t, 0, {Number(t.text == "pi" ? pi<Decimal>() : e<Decimal>())}});
        } else
            program.push_back({I::Load, t});
    }
    void conditional(const T& t, int depth, bool ternary) {
        auto start = program.size();
        program.push_back({I::Branch, t});
        expression(0, depth + 1);
        if (ternary)
            require(":");
        else if (!accept(",") && !accept(";"))
            throw error(peek(), "Expected false branch");
        auto end = program.size();
        program.push_back({I::Jump, t});
        program[start].target = program.size();
        expression(0, depth + 1);
        program[end].target = program.size();
    }
    void expression(int minimum, int depth) {
        if (depth > 64)
            throw error(peek(), "Nesting exceeds 64 levels");
        prefix(depth);
        for (;;) {
            auto t = peek();
            if (!minimum && accept("?")) {
                conditional(t, depth, true);
                break;
            }
            if (perOperator()) {
                t.kind = T::Op;
                t.text = "/";
            }
            bool implicit = implicitProduct();
            int p = t.text == "+" || t.text == "-"               ? 10
                    : t.text == "*" || t.text == "/" || implicit ? 20
                    : t.text == "==" || t.text == "!=" || t.text == "<" || t.text == "<=" ||
                            t.text == ">" || t.text == ">="
                        ? 5
                    : t.text == "^" ? 40
                                    : 0;
            if (!p || p < minimum)
                break;
            if (implicit) {
                if (tokens[index - 1].kind == T::Name && t.kind == T::Name)
                    throw error(t, "Insert * or / between names");
                t.text = "*";
            } else
                take();
            expression(p + (p == 40 ? 0 : 1), depth + 1);
            if (t.text == "/" && implicitProduct())
                throw error(peek(), "Use * or parentheses to clarify division");
            program.push_back({I::Combine, t, 2});
        }
    }

  public:
    explicit Parser(const std::vector<T>& v) : tokens(v) {}
    Result<Program> run() {
        try {
            expression(0, 0);
            if (accept("to")) {
                auto t = peek();
                auto target = measure();
                while (peek().text == "*" || peek().text == "/" || peek().text == "per") {
                    bool divide = take().text != "*";
                    target = target.product(measure(), divide);
                }
                if (target.preferred.empty() || unit(target.preferred) == nullptr ||
                    target.value.compare(unit(target.preferred)->factor) != 0)
                    throw error(t, "Use a registered target unit");
                program.push_back({I::Convert, t, 1, target});
            }
            if (peek().kind != T::End)
                throw error(peek(), "Expected an operator or 'to'");
            return std::move(program);
        } catch (Error& e) {
            return std::unexpected(e);
        } catch (const std::exception& e) {
            return std::unexpected(error(peek(), e.what()));
        }
    }
};
Quantity combine(std::string_view op, const Quantity& a, const Quantity& b) {
    if (op == "+")
        return a.sum(b);
    if (op == "-")
        return a.sum(b, true);
    if (op == "*" || op == "/")
        return a.product(b, op == "/");
    if (op != "^") {
        if (a.dim != b.dim)
            throw std::domain_error("Use compatible dimensions");
        int c = a.value.compare(b.value);
        return {int(op == "=="   ? c == 0
                    : op == "!=" ? c != 0
                    : op == "<"  ? c < 0
                    : op == "<=" ? c <= 0
                    : op == ">"  ? c > 0
                                 : c >= 0)};
    }
    auto r = b.value.exact();
    if (b.dim != Dimension{} || !r || denominator(*r) != 1 || abs(*r) > 1024)
        throw std::domain_error("Use an integer exponent from -1024 to 1024");
    return a.power(r->convert_to<int>());
}
} // namespace
Result<Program> parse(std::string_view text) {
    auto t = tokenize(text);
    if (!t)
        return std::unexpected(t.error());
    return Parser(*t).run();
}
Result<Quantity> evaluate(const Program& program, const Variables& vars, const Resolver& resolve,
                          const Gatherer& gather) {
    std::vector<Quantity> stack;
    struct Guard {
        size_t pc, stack, marks;
    };
    std::vector<Guard> guards;
    std::vector<size_t> marks;
    for (size_t pc = 0; pc < program.size();) {
        const auto& i = program[pc++];
        auto& t = i.token;
        try {
            if (i.arity < 0 || size_t(i.arity) > stack.size())
                throw std::domain_error("Missing operand");
            switch (i.code) {
            case I::Push:
                stack.push_back(i.literal);
                break;
            case I::Branch:
                if (stack.empty() || stack.back().dim != Dimension{})
                    throw error(t, "Expected dimensionless condition");
                if (!stack.back().value.compare(0))
                    pc = i.target;
                stack.pop_back();
                break;
            case I::Guard:
                guards.push_back({i.target, stack.size(), marks.size()});
                break;
            case I::Success:
                if (guards.empty())
                    throw error(t, "Missing guard");
                guards.pop_back();
                [[fallthrough]];
            case I::Jump:
                pc = i.target;
                break;
            case I::Begin:
                marks.push_back(stack.size());
                break;
            case I::Aggregate: {
                if (marks.empty() || marks.back() > stack.size())
                    throw error(t, "Missing range");
                auto start = marks.back();
                marks.pop_back();
                auto q = invokeFunction(t.text, stack.begin() + start, stack.end());
                stack.resize(start);
                stack.push_back(std::move(q));
                break;
            }
            case I::Gather:
                if (gather) {
                    auto items = gather(t, i.target != 0);
                    if (!items)
                        throw items.error();
                    for (auto& v : *items)
                        stack.push_back(std::move(v));
                    break;
                }
                [[fallthrough]];
            case I::Load: {
                if (resolve) {
                    auto q = resolve(t);
                    if (!q)
                        throw q.error();
                    stack.push_back(std::move(*q));
                    break;
                }
                if (t.kind == T::CounterTotal || t.kind == T::CounterRemaining)
                    throw error(t, "Counter helpers require a spreadsheet cell");
                auto it = vars.find(t.text);
                if (it == vars.end())
                    throw error(t, "Define '" + t.text + "' first");
                stack.push_back(it->second);
                break;
            }
            case I::Combine: {
                if (stack.size() < 2)
                    throw error(t, "Missing operand");
                auto b = stack.back();
                stack.pop_back();
                stack.back() = combine(t.text, stack.back(), b);
                break;
            }
            case I::Call: {
                if (!i.arity)
                    throw error(t, "Missing argument");
                auto result = invokeFunction(t.text, stack.end() - i.arity, stack.end());
                stack.resize(stack.size() - i.arity);
                stack.push_back(result);
                break;
            }
            case I::Convert:
                if (stack.empty() || stack.back().dim != i.literal.dim)
                    throw error(t, "Incompatible conversion");
                stack.back().preferred = i.literal.preferred;
                break;
            }
            continue;
        } catch (Error& e) {
            if (guards.empty())
                return std::unexpected(e);
        } catch (const std::exception& e) {
            if (guards.empty())
                return std::unexpected(error(t, e.what()));
        }
        auto guard = guards.back();
        guards.pop_back();
        stack.resize(guard.stack);
        marks.resize(guard.marks);
        pc = guard.pc;
    }
    if (stack.size() != 1)
        return std::unexpected(Error{0, 0, "Expected one expression"});
    return stack.front();
}
Result<Quantity> evaluate(std::string_view text, const Variables& vars) {
    auto p = parse(text);
    if (!p)
        return std::unexpected(p.error());
    return evaluate(*p, vars);
}
} // namespace thickmarks
