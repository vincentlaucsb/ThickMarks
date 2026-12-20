#include <thickmarks/markdown.hpp>
namespace thickmarks {
namespace {
std::string escape(std::string_view text, bool code = false) {
    std::string out;
    for (char c : text) {
        if (c == '|' || (!code && std::string_view("\\`*_[]~<>#").find(c) != text.npos))
            out += '\\';
        if (!code && c == '&')
            out += "&amp;";
        else
            out += c;
    }
    return out;
}
std::string literal(std::string_view s) {
    size_t run = 0, longest = 0;
    for (char c : s) {
        run = c == '`' ? run + 1 : 0;
        longest = std::max(run, longest);
    }
    std::string fence(longest + 1, '`');
    return fence + " " + escape(s, true) + " " + fence;
}
} // namespace
std::string markdown(const std::vector<Line>& lines, const ExportOptions& options) {
    std::string out;
    bool table = false;
    int index = -1;
    for (auto& line : lines) {
        ++index;
        if (!line.result) {
            if (table)
                out += "\n";
            table = false;
            auto hash = line.source.find('#');
            if (hash != line.source.npos) {
                auto title = line.source.substr(hash);
                size_t depth = 0;
                while (depth < title.size() && title[depth] == '#' && depth < 6)
                    ++depth;
                if (depth < title.size() && title[depth] == ' ')
                    ++depth;
                out += title.substr(0, depth) + escape(title.substr(depth)) + "\n";
            }
            out += "\n";
            continue;
        }
        if (!table) {
            out += "| Expression | Result |\n|---|---:|\n";
            table = true;
        }
        out += "| " + literal(line.source) + " | ";
        if (auto& r = *line.result; r) {
            auto& q = *r;
            auto original = format(q);
            out += (q.value.exact() ? "" : "≈ ") + escape(original);
            if (index == options.active && !options.unit.empty()) {
                auto shown = format(q, options.unit);
                if (shown != original)
                    out += "<br>Display: " + escape(shown);
            }
            if (options.includeTape && q.dim == Dimension{1}) {
                auto t = tape(q, options.divisions, options.mode);
                std::string name = options.mode == Rounding::Down ? "Down"
                                   : options.mode == Rounding::Up ? "Up"
                                                                  : "Nearest";
                out += "<br>" + name + " 1/" + std::to_string(options.divisions) +
                       "\": " + fractional(*t.mark.exact());
            }
        } else
            out += "Error: " + escape(r.error().message);
        out += " |\n";
    }
    return out;
}
} // namespace thickmarks
