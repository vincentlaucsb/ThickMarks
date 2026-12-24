#pragma once
#include <atomic>
#include <string>
#include <vector>

namespace thickmarks {
struct InkPoint {
    float x, y;
};
using InkBatch = std::vector<std::vector<InkPoint>>;
struct InkWord {
    float x, y, width, height;
    std::vector<std::string> candidates;
};
struct InkResult {
    std::vector<std::string> installed;
    std::vector<InkWord> words;
    std::string message;
    std::string phrase() const;
};
InkResult recognizeInk(const InkBatch&, const std::atomic_bool& cancelled);
} // namespace thickmarks
