#include <cctype>
#include <thickmarks/engine.hpp>
namespace thickmarks {
Result<std::vector<Token>> tokenize(std::string_view s) {
    using T = Token;
    if (s.size() > 4096)
        return std::unexpected(Error{0, s.size(), "Limit each line to 4096 bytes"});
    std::vector<Token> out;
    size_t i = 0;
    auto digit = [&](size_t j) { return j < s.size() && s[j] >= '0' && s[j] <= '9'; };
    auto letter = [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    };
    static constexpr std::pair<std::string_view, std::string_view> aliases[] = {
        {"×", "*"},   {"·", "*"},   {"÷", "/"},   {"−", "-"},   {"′", "'"},   {"’", "'"},
        {"″", "\""},  {"”", "\""},  {"²", "^2"},  {"³", "^3"},  {"π", "pi"},  {"½", "1/2"},
        {"¼", "1/4"}, {"¾", "3/4"}, {"⅓", "1/3"}, {"⅔", "2/3"}, {"⅛", "1/8"}, {"⅜", "3/8"},
        {"⅝", "5/8"}, {"⅞", "7/8"}, {"⅕", "1/5"}, {"⅖", "2/5"}, {"⅗", "3/5"}, {"⅘", "4/5"},
        {"⅙", "1/6"}, {"⅚", "5/6"}, {"⅐", "1/7"}, {"⅑", "1/9"}, {"⅒", "1/10"}};
    while (i < s.size() && s[i] != '#') {
        if (std::isspace((unsigned char)s[i])) {
            ++i;
            continue;
        }
        if (out.size() >= 512)
            return std::unexpected(Error{i, 1, "Too many tokens"});
        size_t start = i;
        auto kind = T::Op;
        std::string text;
        if (digit(i) || (s[i] == '.' && digit(i + 1))) {
            kind = T::Num;
            while (digit(i))
                ++i;
            if (i < s.size() && s[i] == '.') {
                ++i;
                while (digit(i))
                    ++i;
            }
            if (i < s.size() && (s[i] == 'e' || s[i] == 'E') &&
                (digit(i + 1) || (i + 1 < s.size() && (s[i + 1] == '+' || s[i + 1] == '-')))) {
                ++i;
                if (!digit(i))
                    ++i;
                if (!digit(i))
                    return std::unexpected(Error{start, i - start, "Expected exponent digits"});
                while (digit(i))
                    ++i;
            }
        } else if (letter(s[i])) {
            kind = T::Name;
            while (i < s.size() && (digit(i) || letter(s[i])))
                ++i;
        } else if (std::string_view("+-*/^(),$\"'").find(s[i]) != s.npos) {
            if (s[i] == '"' || s[i] == '\'')
                kind = T::Name;
            ++i;
        } else {
            for (auto [src, dst] : aliases)
                if (s.substr(i).starts_with(src)) {
                    i += src.size();
                    text = dst;
                    if (dst.size() > 1 && dst[1] == '/')
                        kind = T::Vulgar;
                    if (dst == "'" || dst == "\"" || dst == "pi")
                        kind = T::Name;
                    break;
                }
            if (i == start)
                return std::unexpected(Error{i, 1, "Unexpected character"});
        }
        if (text.empty())
            text = s.substr(start, i - start);
        // Accept familiar two-word forms only when the combined alias is registered.
        if (kind == T::Name && !out.empty() && out.back().kind == T::Name) {
            auto& prev = out.back();
            if ((prev.text == "square" || prev.text == "cubic" || prev.text == "board" ||
                 prev.text == "sq" || prev.text == "cu" || prev.text == "watt" ||
                 prev.text == "kilowatt" || prev.text == "US") &&
                unit(prev.text + text)) {
                prev.text += text;
                prev.length = i - prev.offset;
                continue;
            }
        }
        out.push_back({kind, std::move(text), start, i - start});
    }
    out.push_back({T::End, "", i, 0});
    return out;
}
} // namespace thickmarks
