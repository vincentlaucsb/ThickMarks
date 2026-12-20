#pragma once
#include "engine.hpp"
namespace thickmarks {
std::string fractional(const Rational& inches, bool feet = false);
std::string format(const Quantity&, std::string id = {}, bool decimal = false);
std::vector<std::string> conversions(Dimension);
struct Tape {
    Number inches, mark, difference;
    int divisions;
    Rounding mode;
};
Tape tape(const Quantity&, int divisions = 16, Rounding mode = Rounding::Nearest);
} // namespace thickmarks
