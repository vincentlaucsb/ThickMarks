#pragma once
#include "format.hpp"
#include <functional>
#include <optional>
namespace thickmarks {
struct Line {
    std::string source, name;
    std::optional<Result<Quantity>> result;
};
class Scratchpad {
    struct Entry {
        std::string name;
        size_t start = 0;
        std::optional<Result<Program>> compiled;
        explicit Entry(std::string_view);
    };
    std::map<std::string, Entry, std::less<>> cache;
    std::vector<Line> lines_;
    Variables external;

  public:
    bool update(std::string_view text, const std::function<bool()>& cancelled = {},
                const Variables& inputs = {});
    const std::vector<Line>& lines() const {
        return lines_;
    }
};
} // namespace thickmarks
