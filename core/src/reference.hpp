#pragma once
#include <thickmarks/book.hpp>
namespace thickmarks {
namespace {
using namespace std;
struct Ref {
    string sheet, name;
    optional<Address> first, last;
    explicit Ref(string_view s) {
        auto dot = s.rfind('.');
        if (dot != s.npos) {
            sheet = s.substr(0, dot);
            if (sheet.size() > 1 && sheet.front() == '\'') {
                sheet = sheet.substr(1, sheet.size() - 2);
                for (size_t i = 0; (i = sheet.find("''", i)) != sheet.npos; ++i)
                    sheet.erase(i, 1);
            }
            s.remove_prefix(dot + 1);
        }
        auto colon = s.find(':');
        name = s.substr(0, colon);
        first = address(name);
        if (colon != s.npos)
            last = address(s.substr(colon + 1));
    }
    string str() const {
        return (sheet.empty() ? "" : qualifier(sheet)) + (first ? first->str() : name) +
               (last ? ":" + last->str() : "");
    }
};
bool valid(Pos p) {
    return p.row >= 0 && p.row < 1048576 && p.col >= 0 && p.col < 16384;
}
template <class F> string transform(string s, F edit) {
    auto program = parse(s);
    if (!program)
        return s;
    // Postfix loads retain left-to-right source order, including conditional arms.
    for (auto i = program->rbegin(); i != program->rend(); ++i) {
        if (i->code != Instruction::Load && i->code != Instruction::Gather)
            continue;
        const auto& t = i->token;
        Ref r(t.text);
        if (auto next = edit(r); next != t.text)
            s.replace(t.offset, t.length, next);
    }
    return s;
}
template <class Map, class F> void shift(Map& m, F map) {
    Map next;
    for (auto& [key, value] : m)
        if (auto p = map(address(key).value().pos))
            next[label(*p)] = std::move(value);
    m = std::move(next);
}
} // namespace
} // namespace thickmarks
