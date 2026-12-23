#include <boost/math/constants/constants.hpp>
#include <initializer_list>
#include <thickmarks/engine.hpp>
namespace thickmarks {
namespace {
using I = Instruction;
using T = Token;
Error error(const T& t, std::string msg) {
    return {t.offset, t.length, std::move(msg)};
}
bool function(std::string_view s) {
    return s == "sqrt" || s == "min" || s == "max" || s == "round" || s == "floor" || s == "ceil" ||
           s == "abs";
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
        if (function(t.text)) {
            require("(");
            int count = 0;
            do {
                expression(0, depth + 1);
                ++count;
            } while (accept(","));
            require(")");
            if (count != 1 && t.text != "min" && t.text != "max")
                throw error(t, "Expected one argument");
            program.push_back({I::Call, t, count});
        } else if (t.text == "pi" || t.text == "e") {
            using namespace boost::math::constants;
            program.push_back(
                {I::Push, t, 0, {Number(t.text == "pi" ? pi<Decimal>() : e<Decimal>())}});
        } else
            program.push_back({I::Load, t});
    }
    void expression(int minimum, int depth) {
        if (depth > 64)
            throw error(peek(), "Nesting exceeds 64 levels");
        prefix(depth);
        for (;;) {
            auto t = peek();
            if (perOperator()) {
                t.kind = T::Op;
                t.text = "/";
            }
            bool implicit = implicitProduct();
            int p = t.text == "+" || t.text == "-"               ? 10
                    : t.text == "*" || t.text == "/" || implicit ? 20
                    : t.text == "^"                              ? 40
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
    auto r = b.value.exact();
    if (b.dim != Dimension{} || !r || denominator(*r) != 1 || abs(*r) > 1024)
        throw std::domain_error("Use an integer exponent from -1024 to 1024");
    return a.power(r->convert_to<int>());
}
Quantity call(std::string_view name, std::vector<Quantity>::iterator begin,
              std::vector<Quantity>::iterator end) {
    Quantity a = *begin;
    if (name == "sqrt")
        return a.root();
    if (name == "negate" || name == "abs") {
        if (name == "negate" || a.value.compare(0) < 0)
            a.value = Number() - a.value;
    } else if (name == "min" || name == "max") {
        for (auto it = begin + 1; it != end; ++it) {
            if (it->dim != a.dim)
                throw std::domain_error("Use compatible arguments");
            if ((name == "min" ? 1 : -1) * it->value.compare(a.value) < 0)
                a = *it;
        }
    } else {
        auto u = unit(a.preferred == "ft-in" ? "in" : a.preferred);
        Number factor(u ? u->factor : Rational(1));
        a.value = (a.value / factor)
                      .rounded(name == "round"  ? Rounding::Nearest
                               : name == "ceil" ? Rounding::Up
                                                : Rounding::Down) *
                  factor;
    }
    return a;
}
} // namespace
Result<Program> parse(std::string_view text) {
    auto t = tokenize(text);
    if (!t)
        return std::unexpected(t.error());
    return Parser(*t).run();
}
Result<Quantity> evaluate(const Program& program, const Variables& vars) {
    std::vector<Quantity> stack;
    for (const auto& i : program) {
        auto& t = i.token;
        try {
            if (i.arity < 0 || size_t(i.arity) > stack.size())
                throw std::domain_error("Missing operand");
            switch (i.code) {
            case I::Push:
                stack.push_back(i.literal);
                break;
            case I::Load: {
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
                auto result = call(t.text, stack.end() - i.arity, stack.end());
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
        } catch (Error& e) {
            return std::unexpected(e);
        } catch (const std::exception& e) {
            return std::unexpected(error(t, e.what()));
        }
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
