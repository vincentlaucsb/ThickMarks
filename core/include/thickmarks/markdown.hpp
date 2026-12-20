#pragma once
#include "scratchpad.hpp"
namespace thickmarks {
struct ExportOptions {
    int divisions = 16;
    Rounding mode = Rounding::Nearest;
    int active = -1;
    std::string unit;
    bool includeTape = true;
};
std::string markdown(const std::vector<Line>&, const ExportOptions& options = {});
} // namespace thickmarks
