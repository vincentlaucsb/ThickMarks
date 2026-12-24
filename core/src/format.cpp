#include <thickmarks/format.hpp>
namespace thickmarks {
std::string fractional(const Rational& inches, bool feet) {
    Integer n = abs(numerator(inches)), d = denominator(inches), whole = n / d;
    std::string s = inches < 0 ? "-" : "";
    if (feet && whole >= 12) {
        s += Integer(whole / 12).str() + "'";
        whole %= 12;
        if (whole == 0 && n % d == 0)
            return s;
        s += " ";
    }
    if (whole != 0 || n % d == 0)
        s += whole.str();
    if (n % d != 0) {
        if (whole != 0)
            s += " ";
        s += Integer(n % d).str() + "/" + d.str();
    }
    return s + "\"";
}
namespace {
std::string dimensions(Dimension d) {
    std::string result;
    auto append = [&](std::string id, int p) {
        if (!p)
            return;
        if (!result.empty())
            result += "·";
        result += id;
        if (p != 1)
            result += "^" + std::to_string(p);
    };
    append("kg", d.mass);
    append("m", d.length);
    append("s", d.time);
    append("A", d.current);
    append("USD", d.currency);
    append("deg", d.angle);
    return result;
}
} // namespace
std::string format(const Quantity& q, std::string id, bool decimal) {
    if (id.empty())
        id = q.preferred;
    bool feet = id == "ft-in";
    if (feet || id == "decimal-in") {
        decimal |= id == "decimal-in";
        id = "in";
    }
    auto u = unit(id);
    if (!id.empty() && !u)
        throw std::domain_error("Unknown display unit");
    Number n = u ? q.in(id) : q.value;
    if (id == "in" && n.exact() && !decimal)
        return fractional(*n.exact(), feet);
    std::string s = n.str(decimal);
    if (u && u->id.starts_with("USD/")) {
        auto amount = s.starts_with("-") ? "-$" + s.substr(1) : "$" + s;
        return amount + u->symbol.substr(3);
    }
    if (id == "USD")
        return s.starts_with("-") ? "-$" + s.substr(1) : "$" + s;
    std::string label = u ? u->symbol : dimensions(q.dim);
    return label.empty() ? s : s + (id == "in" ? "\"" : " " + label);
}
std::vector<std::string> conversions(Dimension d) {
    if (d == Dimension{1})
        return {"in", "decimal-in", "ft-in", "mm", "cm", "m", "ft", "yd", "mi", "km"};
    if (d == Dimension{2})
        return {"in2", "ft2", "cm2", "m2", "mm2", "yd2", "acre"};
    if (d == Dimension{3})
        return {"in3", "ft3", "bf",   "L",    "gal", "m3", "mL", "qt",
                "pt",  "cup", "floz", "tbsp", "tsp", "cL", "dL", "cm3"};
    std::vector<std::string> ids;
    for (auto& u : units())
        if (u.dim == d)
            ids.push_back(u.id);
    return ids;
}
Tape tape(const Quantity& q, int divisions, Rounding mode) {
    if (divisions < 2 || divisions > 64 || (divisions & (divisions - 1)))
        throw std::domain_error("Expected a power of two from 2 to 64");
    auto inches = q.in("in");
    auto steps = (inches * divisions).rounded(mode);
    // Boost's decimal-to-integer conversion negates ilogb(0), which overflows.
    Rational count = 0;
    if (auto exact = steps.exact())
        count = *exact;
    else if (auto value = steps.decimal(); value != 0)
        count = value.convert_to<Integer>();
    Number mark(Rational(count / divisions));
    return {inches, mark, mark - inches, divisions, mode};
}
} // namespace thickmarks
