#include <set>
#include <thickmarks/scratchpad.hpp>
namespace thickmarks {
namespace {
std::string_view trim(std::string_view s) {
    auto start = s.find_first_not_of(" \r\t");
    if (start == s.npos)
        return {};
    return s.substr(start, s.find_last_not_of(" \r\t") - start + 1);
}
} // namespace
Scratchpad::Entry::Entry(std::string_view s) {
    s = s.substr(0, s.find('#'));
    if (trim(s).empty())
        return;
    auto equals = s.find('=');
    if (equals != s.npos) {
        auto lhs = trim(s.substr(0, equals));
        auto tokens = tokenize(lhs);
        static const std::set<std::string_view> reserved = {"pi",  "e",   "to",    "sqrt", "min",
                                                            "max", "abs", "floor", "ceil", "round"};
        if (!tokens || tokens->size() != 2 || tokens->front().kind != Token::Name ||
            unit(tokens->front().text) || reserved.contains(tokens->front().text)) {
            compiled = std::unexpected(
                Error{0, equals, "Use a variable name other than a unit, function or constant"});
            return;
        }
        name = lhs;
        start = equals + 1;
    }
    compiled = parse(s.substr(start));
}
bool Scratchpad::update(std::string_view text, const std::function<bool()>& cancelled) {
    Variables vars;
    std::vector<Line> next;
    // Move reusable entries into this revision. Cancellation drops all work in progress
    // without changing the published lines or retaining any newly parsed programs.
    decltype(cache) staged;
    size_t budget = 8 * 1024 * 1024;
    bool changed = false;
    do {
        if (cancelled && cancelled())
            return false;
        auto end = text.find('\n');
        std::string key(text.substr(0, end));
        auto it = staged.find(key);
        bool transient = false;
        if (it == staged.end()) {
            auto existing = cache.extract(key);
            it = existing.empty() ? staged.try_emplace(key, key).first
                                  : staged.insert(std::move(existing)).position;
            const auto& program = it->second.compiled;
            const size_t slots = program && *program ? (*program)->capacity() : 0;
            const size_t cost = sizeof(Entry) + key.size() + slots * sizeof(Instruction);
            transient = cost > budget;
            if (!transient)
                budget -= cost;
        }
        const auto& entry = it->second;
        size_t i = next.size();
        changed |= i >= lines_.size() || lines_[i].source != key;
        if (!changed)
            next.push_back(lines_[i]);
        else {
            Line line{std::move(key), entry.name};
            if (entry.compiled) {
                auto& p = *entry.compiled;
                if (p)
                    line.result = evaluate(*p, vars);
                else
                    line.result = std::unexpected(p.error());
                if (!*line.result)
                    line.result->error().offset += entry.start;
            }
            next.push_back(std::move(line));
        }
        const auto& line = next.back();
        if (transient)
            staged.erase(it);
        if (!line.name.empty()) {
            if (*line.result)
                vars[line.name] = **line.result;
            else
                vars.erase(line.name);
        }
        if (end == text.npos)
            break;
        text.remove_prefix(end + 1);
    } while (true);
    lines_ = std::move(next);
    cache.swap(staged);
    return true;
}
} // namespace thickmarks
