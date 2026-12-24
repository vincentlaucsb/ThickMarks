#include "whitespace.hpp"
#include <algorithm>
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
        {"×", "*"},   {"·", "*"},   {"÷", "/"},   {"−", "-"},   {"′", "'"},    {"’", "'"},
        {"″", "\""},  {"”", "\""},  {"²", "^2"},  {"³", "^3"},  {"π", "pi"},   {"½", "1/2"},
        {"¼", "1/4"}, {"¾", "3/4"}, {"⅓", "1/3"}, {"⅔", "2/3"}, {"⅛", "1/8"},  {"⅜", "3/8"},
        {"⅝", "5/8"}, {"⅞", "7/8"}, {"⅕", "1/5"}, {"⅖", "2/5"}, {"⅗", "3/5"},  {"⅘", "4/5"},
        {"⅙", "1/6"}, {"⅚", "5/6"}, {"⅐", "1/7"}, {"⅑", "1/9"}, {"⅒", "1/10"}, {"⁄", "/"}};
    while (i < s.size()) {
        i = skipSpaces(s, i);
        if (i == s.size() || (s[i] == '#' && !s.substr(i).starts_with("#REF!")))
            break;
        if (out.size() >= 512)
            return std::unexpected(Error{i, 1, "Too many tokens"});
        size_t start = i;
        auto kind = T::Op;
        std::string text;
        if (s.substr(i).starts_with("#REF!")) {
            kind = T::Name;
            i += 5;
        } else if (digit(i) || (s[i] == '.' && digit(i + 1))) {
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
        } else if (letter(s[i]) || (s[i] == '$' && i + 1 < s.size() && letter(s[i + 1])) ||
                   (s[i] == '\'' && s.find("'.", i + 1) != s.npos &&
                    (out.empty() || out.back().kind == T::Op))) {
            kind = T::Name;
            auto word = [&] {
                while (i < s.size() && (digit(i) || letter(s[i]) || s[i] == '$'))
                    ++i;
            };
            if (s[i] == '\'') {
                ++i;
                while (i < s.size()) {
                    if (s[i++] != '\'')
                        continue;
                    if (i == s.size() || s[i] != '\'')
                        break;
                    ++i;
                }
            } else
                word();
            if (i + 1 < s.size() && s[i] == '.' &&
                !((s.substr(start, i - start) == "FL" || s.substr(start, i - start) == "fl" ||
                   s.substr(start, i - start) == "Fl") &&
                  (s.substr(i + 1, 2) == "oz" || s.substr(i + 1, 2) == "Oz" ||
                   s.substr(i + 1, 2) == "OZ")) &&
                (letter(s[i + 1]) || s[i + 1] == '$')) {
                ++i;
                word();
            }
        } else if (std::string_view("+-*/^(),:;?=<>!$\"'").find(s[i]) != s.npos) {
            if (i + 1 < s.size() && s[i + 1] == '=' && std::string_view("=!<>").contains(s[i]))
                ++i;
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
        // Punctuation belongs to a recognized unit phrase, never to an adjacent decimal.
        const bool fluid = text == "fl" || text == "Fl" || text == "FL";
        if (fluid || text == "sq" || text == "cu") {
            auto next = i;
            if (next < s.size() && s[next] == '.')
                ++next;
            next = skipSpaces(s, next);
            auto end = next;
            while (end < s.size() && letter(s[end]))
                ++end;
            auto word = s.substr(next, end - next);
            auto combined = fluid ? "floz" : text + std::string(word);
            bool valid =
                fluid ? (word == "oz" || word == "Oz" || word == "OZ") : unit(combined) != nullptr;
            if (valid && !digit(end)) {
                text = std::move(combined);
                i = end;
                if (i < s.size() && s[i] == '.' && !digit(i + 1))
                    ++i;
            }
        }
        // A hyphen joins watt-hours and amp-hours only when the spelling is registered.
        if (kind == T::Name && i < s.size() && s[i] == '-' && s.substr(i + 1).starts_with("hour")) {
            auto end = i + 5;
            if (end < s.size() && s[end] == 's')
                ++end;
            auto combined = text + std::string(s.substr(i + 1, end - i - 1));
            if ((end == s.size() || (!letter(s[end]) && !digit(end))) && unit(combined)) {
                text = std::move(combined);
                i = end;
            }
        }
        // Merge registered phrases from the right, e.g. "US fluid ounces".
        while (kind == T::Name && !out.empty() && out.back().kind == T::Name) {
            const auto& prefix = out.back().text;
            static constexpr std::string_view prefixes[] = {
                "square",   "cubic", "board",  "W",        "kW",         "mW",       "MW",
                "A",        "mA",    "US",     "fluid",    "watt",       "kilowatt", "milliwatt",
                "megawatt", "amp",   "ampere", "milliamp", "milliampere"};
            if (std::ranges::find(prefixes, prefix) == std::end(prefixes))
                break;
            auto combined = prefix + text;
            if (!unit(combined))
                break;
            text = std::move(combined);
            start = out.back().offset;
            out.pop_back();
        }
        out.push_back({kind, std::move(text), start, i - start});
    }
    out.push_back({T::End, "", i, 0});
    return out;
}
} // namespace thickmarks
