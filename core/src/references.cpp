#include "reference.hpp"
#include <algorithm>
#include <thickmarks/book.hpp>
namespace thickmarks {
void Book::rewrite(const std::function<std::string(const Document&, std::string_view)>& change) {
    for (auto& d : project.documents) {
        if (d.sheet) {
            if (!d.info.formulas)
                continue;
            for (int r = 0; r < d.sheet->rows(); ++r)
                for (int c = 0; c < d.sheet->cols(); ++c) {
                    auto s = d.sheet->raw({r, c});
                    auto counter = CounterField::read(s);
                    if (counter)
                        s = counter->counter;
                    if (!s.starts_with('='))
                        continue;
                    auto updated = "=" + change(d, std::string_view(s).substr(1));
                    if (s != updated)
                        d.sheet->set({r, c}, counter
                                                 ? CounterField{updated, counter->current}.encode()
                                                 : updated);
                }
        } else if (!d.sketch) {
            std::string result;
            std::string_view rest = d.text;
            while (!rest.empty()) {
                auto end = rest.find('\n');
                auto line = rest.substr(0, end);
                auto eq = line.find('=');
                bool assignment = eq != line.npos && !line.substr(eq).starts_with("==") &&
                                  (!eq || !std::string_view("!<>").contains(line[eq - 1])) &&
                                  eq < line.find('#');
                auto start = assignment ? eq + 1 : 0;
                result += line.substr(0, start);
                result += change(d, line.substr(start));
                if (end == rest.npos)
                    break;
                result += '\n';
                rest.remove_prefix(end + 1);
            }
            d.text = std::move(result);
        }
    }
}
std::string Book::copied(std::string source, Pos delta) {
    if (auto counter = CounterField::read(source))
        return CounterField{copied(counter->counter, delta), counter->current}.encode();
    if (!source.starts_with('='))
        return source;
    return "=" + transform(source.substr(1), [&](Ref& r) {
               for (auto a : {&r.first, &r.last})
                   if (*a) {
                       if (!(*a)->fixedCol)
                           (*a)->pos.col += delta.col;
                       if (!(*a)->fixedRow)
                           (*a)->pos.row += delta.row;
                       if (!valid((*a)->pos))
                           return std::string("#REF!");
                   }
               return r.str();
           });
}
void Book::alias(const Cell& k, const std::string& name) {
    auto& d = doc(k.sheet);
    auto key = label(k.pos);
    auto old = d.meta.aliases.contains(key) ? d.meta.aliases.at(key) : "";
    d.alias(k.pos, name);
    if (!old.empty())
        rewrite([&](auto& source, auto s) {
            return transform(std::string(s), [&](Ref& r) {
                if (r.name == old &&
                    (r.sheet.empty() ? source.info.id == k.sheet : r.sheet == d.info.name))
                    r.name = name.empty() ? key : name;
                return r.str();
            });
        });
    rebuild();
}
void Book::rename(const std::string& id, const std::string& title) {
    if (title.empty() || title.find_first_of("\r\n#") != title.npos ||
        std::ranges::any_of(project.documents,
                            [&](auto& d) { return d.info.name == title && d.info.id != id; }))
        throw std::invalid_argument("Choose a unique item name without # or line breaks");
    auto& d = doc(id);
    if (d.sheet)
        rewrite([&](auto&, auto s) {
            return transform(std::string(s), [&](Ref& r) {
                if (r.sheet == d.info.name)
                    r.sheet = title;
                return r.str();
            });
        });
    d.info.name = title;
    rebuild();
}
void Book::structure(const std::string& id, bool rows, int index, bool remove) {
    auto& d = doc(id);
    auto axis = [&](Pos& p) -> int& { return rows ? p.row : p.col; };
    auto map = [&](Pos p) -> std::optional<Pos> {
        auto& x = axis(p);
        if (remove && x == index)
            return {};
        if (x >= index)
            x += remove ? -1 : 1;
        return p;
    };
    d.sheet->structure(rows, index, remove);
    rewrite([&](auto& source, auto s) {
        return transform(std::string(s), [&](Ref& r) {
            if (r.sheet.empty() ? source.info.id != id : r.sheet != d.info.name)
                return r.str();
            if (!r.first) {
                if (auto pos = d.lookup(r.name); pos && !map(*pos))
                    return std::string("#REF!");
            } else if (r.last) {
                auto& a = axis(r.first->pos);
                auto& b = axis(r.last->pos);
                bool reversed = a > b;
                if (reversed)
                    std::swap(a, b);
                if (remove && a == index && b == index)
                    return std::string("#REF!");
                if (index < a || (!remove && index == a))
                    a += remove ? -1 : 1;
                if (index <= b)
                    b += remove ? -1 : 1;
                if (reversed)
                    std::swap(a, b);
            } else if (auto p = map(r.first->pos))
                r.first->pos = *p;
            else
                return std::string("#REF!");
            return r.str();
        });
    });
    shift(rows ? d.meta.rowIds : d.meta.columnIds, map);
    shift(d.meta.aliases, map);
    shift(d.meta.identities, map);
    shift(d.meta.formats, map);
    rebuild();
}
void Book::moveColumn(const std::string& id, int from, int to) {
    auto& d = doc(id);
    int cols = d.sheet->cols();
    if (from < 0 || to < 0 || from >= cols || to >= cols)
        throw std::invalid_argument("Choose a column in the table");
    if (from == to)
        return;
    int insert = to + (to > from);
    structure(id, false, insert, false);
    from += insert <= from;
    move({id, {0, from}}, {0, insert}, d.sheet->rows(), 1);
    auto& ids = d.meta.columnIds;
    if (auto node = ids.extract(label({0, from}))) {
        node.key() = label({0, insert});
        ids.insert(std::move(node));
    }
    structure(id, false, from, true);
}
void Book::move(const Cell& from, Pos to, int height, int width) {
    auto& d = doc(from.sheet);
    auto inside = [&](Pos p, Pos origin) {
        return p.row >= origin.row && p.col >= origin.col && p.row < origin.row + height &&
               p.col < origin.col + width;
    };
    auto translate = [&](Pos p) {
        return Pos{p.row - from.pos.row + to.row, p.col - from.pos.col + to.col};
    };
    if (!valid(to) || !valid({to.row + height - 1, to.col + width - 1}))
        throw std::invalid_argument("Invalid move destination");
    rewrite([&](auto& source, auto s) {
        return transform(std::string(s), [&](Ref& r) {
            if (r.sheet.empty() ? source.info.id == from.sheet : r.sheet == d.info.name)
                for (auto a : {&r.first, &r.last})
                    if (*a && inside((*a)->pos, from.pos))
                        (*a)->pos = translate((*a)->pos);
            return r.str();
        });
    });
    std::vector<Edit> clear, paste;
    for (int i = 0; i < height; ++i)
        for (int j = 0; j < width; ++j) {
            Pos p{from.pos.row + i, from.pos.col + j};
            clear.push_back({{from.sheet, p}, ""});
            paste.push_back({{from.sheet, translate(p)}, d.sheet->raw(p)});
        }
    auto map = [&](Pos p) -> std::optional<Pos> {
        if (inside(p, from.pos))
            return translate(p);
        if (inside(p, to))
            return {};
        return p;
    };
    shift(d.meta.aliases, map);
    shift(d.meta.identities, map);
    shift(d.meta.formats, map);
    clear.insert(clear.end(), paste.begin(), paste.end());
    apply(clear);
    rebuild();
}
} // namespace thickmarks
