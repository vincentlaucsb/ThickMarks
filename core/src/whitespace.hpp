#pragma once
#include <cctype>
#include <string_view>
namespace thickmarks {
// Keep source offsets in UTF-8 bytes, including spaces copied from formatted text.
inline size_t skipSpaces(std::string_view s, size_t i = 0) {
    while (i < s.size()) {
        if (std::isspace(static_cast<unsigned char>(s[i])))
            ++i;
        else if (s.substr(i).starts_with("\u00a0"))
            i += 2;
        else if (s.substr(i).starts_with("\u2009") || s.substr(i).starts_with("\u202f"))
            i += 3;
        else
            break;
    }
    return i;
}
} // namespace thickmarks
