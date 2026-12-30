#include "reference.hpp"
#include <algorithm>
#include <thickmarks/book.hpp>
#include <thickmarks/views.hpp>
#include <utility>
namespace thickmarks {
namespace {
using namespace std;
Value fault(string tag, Error e) {
    return {Value::Fault, std::move(tag), {}, std::move(e)};
}
Value failure(Error e, bool parse = false) {
    string tag = parse ? "#PARSE!" : "#VALUE!";
    auto& s = e.message;
    if (s.starts_with("#"))
        tag = s.substr(0, s.find(' '));
    else if (s.find("Division by zero") != s.npos)
        tag = "#DIV/0!";
    else if (s.find("dimension") != s.npos || s.find("compatible") != s.npos ||
             s.find("unit") != s.npos)
        tag = "#UNIT!";
    ++e.offset;
    return fault(tag, std::move(e));
}
Value literal(const string& s) {
    if (s.empty())
        return {};
    if (s == "TRUE" || s == "FALSE" || s == "true" || s == "false")
        return {Value::Boolean, s, {int(s == "TRUE" || s == "true")}};
    // Literal fields accept measurements but never execute an external formula.
    if (s.find_first_of("=()<>*^") == s.npos && s.find_first_of("0123456789") != s.npos) {
        auto code = parse(s);
        if (code && ranges::none_of(*code, [](auto& i) {
                return i.code == Instruction::Load || i.code == Instruction::Combine;
            })) {
            if (auto q = evaluate(*code))
                return {Value::Numeric, s, *q};
        }
    }
    return {Value::Text, s};
}
} // namespace
std::string qualifier(std::string_view name) {
    auto letter = [](char c) {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
    };
    if (!name.empty() && letter(name.front()) &&
        std::ranges::all_of(name, [&](char c) { return letter(c) || (c >= '0' && c <= '9'); }))
        return std::string(name) + ".";
    std::string s = "'";
    for (char c : name) {
        s += c;
        if (c == '\'')
            s += c;
    }
    return s + "'.";
}
std::optional<int> Value::counterGoal(const Quantity& q) {
    auto n = q.value.exact();
    if (q.dim != Dimension{} || !n || denominator(*n) != 1 || *n < 0 || *n > 2147483647)
        return {};
    return n->convert_to<int>();
}
std::string Value::display(const Display& f) const {
    if (type != Numeric)
        return text;
    if (!text.empty() && f.unit.empty())
        return text;
    try {
        if (number.dim == Dimension{1} && f.unit == "tape")
            return fractional(*tape(number, f.divisions, Rounding(f.rounding)).mark.exact());
        return format(number, number.dim == Dimension{1} ? f.unit : "");
    } catch (const std::exception&) {
        return "#VALUE!";
    }
}
Book::Book(Project p) : project(std::move(p)) {
    rebuild();
}
const Document& Book::doc(const std::string& id) const {
    for (auto& d : project.documents)
        if (d.info.id == id)
            return d;
    throw std::invalid_argument("Missing document");
}
Document& Book::doc(const std::string& id) {
    return const_cast<Document&>(std::as_const(*this).doc(id));
}
Value Book::value(const Cell& key) const {
    if (auto it = nodes.find(key); it != nodes.end())
        return it->second.result;
    return literal(doc(key.sheet).sheet->raw(key.pos));
}
std::string Book::source(const Cell& key) const {
    auto& d = doc(key.sheet);
    auto raw = d.sheet->raw(key.pos);
    if (d.info.formulas)
        if (auto field = CounterField::read(raw))
            return field->counter;
    return raw;
}
Edit Book::input(const Cell& key, std::string formula) const {
    const auto& d = doc(key.sheet);
    if (d.info.formulas && CounterField::wraps(formula)) {
        auto old = CounterField::read(d.sheet->raw(key.pos));
        return {key, CounterField{std::move(formula), old ? old->current : 0}.encode()};
    }
    return {key, std::move(formula)};
}
Edit Book::step(const Cell& key, Step action) const {
    auto v = value(key);
    if (!v.total)
        throw std::invalid_argument("Select a valid counter");
    auto count = v.number.value.exact()->convert_to<int>();
    if (action == Step::Reset)
        count = 0;
    else if (action == Step::Add && count < *v.total)
        ++count;
    else if (action == Step::Subtract && count > 0)
        --count;
    else
        return {key, doc(key.sheet).sheet->raw(key.pos)};
    // A mapped cut must record the dimensions at the time of the click,
    // whether it was made in the grid or the Workshop view.
    auto& d = doc(key.sheet);
    if (!d.meta.views.empty()) {
        auto col = d.meta.columnIds.find(label({0, key.pos.col}));
        auto row = d.meta.rowIds.find(label({key.pos.row, 0}));
        if (col != d.meta.columnIds.end() && row != d.meta.rowIds.end())
            for (const auto& view : d.meta.views)
                if (view.type == "cutlist" && (!view.header || key.pos.row > 0) &&
                    view.columns.at("completed") == col->second)
                    return Projection(*this, d, view)
                        .count(row->second, action == Step::Reset ? "reset"
                                            : action == Step::Add ? "plus"
                                                                  : "minus");
    }
    return {key, CounterField{source(key), count}.encode()};
}
std::string Book::display(const Cell& key) const {
    auto& formats = doc(key.sheet).meta.formats;
    auto it = formats.find(label(key.pos));
    return value(key).display(it == formats.end() ? project.defaults : it->second);
}
std::vector<Cell> Book::targets(const Cell& key, const Token& t) const {
    Ref ref(t.text);
    const Document* target = nullptr;
    for (auto& d : project.documents)
        if (d.sheet && (ref.sheet.empty() ? d.info.id == key.sheet : d.info.name == ref.sheet))
            target = &d;
    if (!target)
        return {};
    auto a = target->lookup(ref.name);
    if (!a)
        return {};
    auto b = ref.last ? ref.last->pos : *a;
    if ((std::abs(a->row - b.row) + 1LL) * (std::abs(a->col - b.col) + 1) > 1000000)
        throw std::length_error("Range exceeds one million cells");
    std::vector<Cell> out;
    for (int r = std::min(a->row, b.row); r <= std::max(a->row, b.row); ++r)
        for (int c = std::min(a->col, b.col); c <= std::max(a->col, b.col); ++c)
            out.push_back({target->info.id, {r, c}});
    return out;
}
void Book::compile(const Cell& key) {
    if (auto old = nodes.extract(key)) {
        for (auto& input : old.mapped().inputs) {
            auto& set = users.at(input);
            set.erase(key);
            if (set.empty())
                users.erase(input);
        }
    }
    auto& d = doc(key.sheet);
    if (!d.info.formulas)
        return;
    auto source = d.sheet->raw(key.pos);
    auto field = CounterField::read(source);
    if (field)
        source = field->counter;
    if (!source.starts_with('='))
        return;
    auto& node = nodes[key];
    auto program = parse(std::string_view(source).substr(1));
    if (!program) {
        node.result = failure(program.error(), true);
        return;
    }
    if (CounterField::wraps(source) && !program->empty() &&
        program->back().code == Instruction::Call && program->back().token.text == "counter") {
        // Evaluate the argument with normal cell dependencies. Progress is
        // independent of that calculation, including when a goal decreases.
        program->pop_back();
        node.current = field ? field->current : 0;
    }
    try {
        for (auto& i : *program)
            if (i.code == Instruction::Load || i.code == Instruction::Gather)
                for (auto& input : targets(key, i.token))
                    node.inputs.insert(input);
    } catch (const std::exception& e) {
        node.inputs.clear();
        node.result = fault("#REF!", {1, source.size() - 1, e.what()});
        return;
    }
    for (auto& input : node.inputs)
        users[input].insert(key);
    node.code = std::move(*program);
}
void Book::run(const Cell& key, Node& node) {
    if (node.code.empty())
        return;
    ++evaluations;
    auto resolve = [&](const Token& t) -> Result<Quantity> {
        auto cells = targets(key, t);
        auto fail = [&](std::string msg) {
            return std::unexpected(Error{t.offset, t.length, std::move(msg)});
        };
        if (cells.empty())
            return fail((t.text == "#REF!" || Ref(t.text).first ? "#REF! " : "#NAME? ") + t.text);
        if (cells.size() != 1)
            return fail("#VALUE! Use a range inside an aggregate");
        auto v = value(cells.front());
        if (v.type == Value::Fault)
            return fail(v.text + " " + v.error.message.substr(0, 500));
        if (t.kind == Token::CounterTotal || t.kind == Token::CounterRemaining) {
            if (!v.total)
                return fail("#VALUE! Expected a counter at " + t.text);
            int current = v.number.value.exact()->convert_to<int>();
            return Quantity{t.kind == Token::CounterTotal ? *v.total
                                                          : std::max(0, *v.total - current)};
        }
        if (v.type == Value::Text)
            return fail("#VALUE! Expected a number at " + t.text);
        return v.number;
    };
    auto gather = [&](const Token& t, bool all) -> Result<std::vector<Quantity>> {
        auto keys = targets(key, t);
        if (keys.empty())
            return std::unexpected(
                Error{t.offset, t.length,
                      t.text == "#REF!" ? "#REF! Deleted reference" : "#NAME? " + t.text});
        std::vector<Quantity> values;
        for (auto& k : keys) {
            auto v = value(k);
            if (v.type == Value::Fault)
                return std::unexpected(
                    Error{t.offset, t.length, v.text + " " + v.error.message.substr(0, 500)});
            if (v.type == Value::Numeric || (all && v.type != Value::Empty))
                values.push_back(v.number);
        }
        return values;
    };
    auto q = evaluate(node.code, {}, resolve, gather);
    if (!q) {
        node.result = failure(q.error());
        return;
    }
    auto& last = node.code.back();
    if (node.current) {
        auto goal = Value::counterGoal(*q);
        if (!goal) {
            node.result =
                fault("#VALUE!", {1, 7, "Counter goal must be a nonnegative whole number"});
            return;
        }
        node.result = {Value::Numeric, {}, {*node.current}, {}, goal};
        return;
    }
    auto& op = last.token.text;
    bool boolean = (last.code == Instruction::Combine && (op == "==" || op == "!=" || op == "<" ||
                                                          op == "<=" || op == ">" || op == ">=")) ||
                   (last.code == Instruction::Call && (op == "and" || op == "or" || op == "not")) ||
                   (last.code == Instruction::Push && (op == "TRUE" || op == "FALSE"));
    if (boolean && std::ranges::any_of(node.code, [](const auto& i) {
            return i.code == Instruction::Branch || i.code == Instruction::Guard;
        }))
        boolean = false;
    node.result = boolean ? Value{Value::Boolean, q->value.compare(0) ? "TRUE" : "FALSE", *q}
                          : Value{Value::Numeric, {}, *q};
}
void Book::calculate(const std::set<Cell>& roots) {
    std::set<Cell> dirty = roots;
    changed.assign(roots.begin(), roots.end());
    for (size_t i = 0; i < changed.size(); ++i) {
        auto it = users.find(changed[i]);
        if (it != users.end())
            for (auto& next : it->second)
                if (dirty.insert(next).second)
                    changed.push_back(next);
    }
    // Explicit DFS stack keeps long chains off the native call stack.
    struct Frame {
        Cell cell;
        Node* node;
        std::set<Cell>::const_iterator next;
    };
    std::vector<Frame> stack;
    std::map<Cell, size_t> active;
    auto push = [&](const Cell& key) {
        auto& n = nodes.at(key);
        active[key] = stack.size();
        stack.push_back({key, &n, n.inputs.begin()});
    };
    for (auto& root : changed) {
        if (!dirty.contains(root) || !nodes.contains(root))
            continue;
        push(root);
        while (!stack.empty()) {
            auto& f = stack.back();
            if (f.next == f.node->inputs.end()) {
                if (dirty.erase(f.cell))
                    run(f.cell, *f.node);
                active.erase(f.cell);
                stack.pop_back();
                continue;
            }
            auto& dep = *f.next++;
            if (!dirty.contains(dep) || !nodes.contains(dep))
                continue;
            auto cycle = active.find(dep);
            if (cycle == active.end()) {
                push(dep);
                continue;
            }
            std::string path;
            for (size_t i = cycle->second; i <= stack.size() && path.size() < 500; ++i) {
                auto& k = i == stack.size() ? dep : stack[i].cell;
                auto& d = doc(k.sheet);
                auto name = label(k.pos);
                if (d.meta.aliases.contains(name))
                    name = d.meta.aliases.at(name);
                if (!path.empty())
                    path += " → ";
                path += qualifier(d.info.name) + name;
            }
            for (size_t i = cycle->second; i < stack.size(); ++i) {
                auto& entry = stack[i];
                dirty.erase(entry.cell);
                entry.node->result =
                    fault("#CYCLE!",
                          {1, doc(entry.cell.sheet).sheet->raw(entry.cell.pos).size() - 1, path});
            }
        }
    }
}
void Book::rebuild() {
    nodes.clear();
    users.clear();
    std::set<Cell> roots;
    for (auto& d : project.documents)
        if (d.sheet && d.info.formulas)
            for (int r = 0; r < d.sheet->rows(); ++r)
                for (int c = 0; c < d.sheet->cols(); ++c) {
                    auto raw = d.sheet->raw({r, c});
                    if (raw.starts_with('=') || raw.starts_with(R"({"counter":)")) {
                        Cell key{d.info.id, {r, c}};
                        compile(key);
                        roots.insert(key);
                    }
                }
    calculate(roots);
}
std::vector<Edit> Book::apply(const std::vector<Edit>& edits) {
    std::vector<Edit> inverse;
    std::set<Cell> roots;
    std::map<std::string, Pos> bounds;
    for (auto& [key, s, log, record, trim] : edits) {
        if (!valid(key.pos) || !doc(key.sheet).sheet)
            throw std::invalid_argument("Invalid edit target");
        auto& shape = bounds[key.sheet];
        auto& sheet = *doc(key.sheet).sheet;
        shape.row = std::max({shape.row, key.pos.row + 1, sheet.rows()});
        shape.col = std::max({shape.col, key.pos.col + 1, sheet.cols()});
        if (int64_t(shape.row) * shape.col > 10000000)
            throw std::length_error("Edit would exceed 10 million fields");
        checkText(s);
    }
    try {
        for (auto& [key, s, log, record, trim] : edits) {
            auto& sheet = *doc(key.sheet).sheet;
            auto previous = sheet.raw(key.pos);
            if (previous == s && log.empty() && !trim)
                continue;
            inverse.push_back({key, std::move(previous)});
            auto extent = sheet.extent(key.pos.row);
            if (key.pos.row >= extent.rows || key.pos.col >= extent.width)
                inverse.back().trim = extent;
            if (!log.empty()) {
                auto& events = doc(key.sheet).meta.history[log];
                inverse.back().log = log;
                if (record)
                    events.push_back(*record);
                else if (!events.empty()) {
                    inverse.back().record = events.back();
                    events.pop_back();
                    if (events.empty())
                        doc(key.sheet).meta.history.erase(log);
                }
            }
            sheet.set(key.pos, s);
            if (trim)
                sheet.trim(key.pos.row, *trim);
            roots.insert(key);
        }
    } catch (...) {
        for (auto it = inverse.rbegin(); it != inverse.rend(); ++it) {
            auto& d = doc(it->cell.sheet);
            if (!it->log.empty()) {
                auto& events = d.meta.history[it->log];
                if (it->record)
                    events.push_back(*it->record);
                else if (!events.empty())
                    events.pop_back();
            }
            d.sheet->set(it->cell.pos, it->source);
            if (it->trim)
                d.sheet->trim(it->cell.pos.row, *it->trim);
        }
        throw;
    }
    for (auto& k : roots)
        compile(k);
    calculate(roots);
    std::ranges::reverse(inverse);
    return inverse;
}
Variables Book::variables(std::string_view source) const {
    Variables vars;
    for (auto& d : project.documents)
        if (d.sheet) {
            for (auto& [key, name] : d.meta.aliases) {
                auto v = value({d.info.id, address(key)->pos});
                if (v.type == Value::Numeric || v.type == Value::Boolean)
                    vars[qualifier(d.info.name) + name] = v.number;
            }
        }
    while (!source.empty()) {
        auto end = source.find('\n');
        if (auto tokens = tokenize(source.substr(0, end)))
            for (auto& t : *tokens)
                if (t.kind == Token::Name && t.text.contains('.') && Ref(t.text).first) {
                    auto keys = targets({}, t);
                    if (keys.size() == 1) {
                        auto v = value(keys[0]);
                        if (v.type == Value::Numeric || v.type == Value::Boolean)
                            vars[t.text] = v.number;
                    }
                }
        if (end == source.npos)
            break;
        source.remove_prefix(end + 1);
    }
    return vars;
}
} // namespace thickmarks
