#include <algorithm>
#include <boost/math/constants/constants.hpp>
#include <thickmarks/engine.hpp>
namespace thickmarks {
const std::vector<Function>& functions() {
    static const std::vector<Function> list = {
        {"abs", 1, 1, "Absolute value"},
        {"sqrt", 1, 1, "Square root"},
        {"round", 1, 1, "Nearest whole unit"},
        {"floor", 1, 1, "Round toward −∞"},
        {"ceil", 1, 1, "Round toward +∞"},
        {"trunc", 1, 1, "Round toward zero"},
        {"cbrt", 1, 1, "Cube root", false, true},
        {"pow", 2, 2, "Integer power"},
        {"mod", 2, 2, "Signed remainder"},
        {"hypot", 2, 3, "Hypotenuse from two or three legs"},
        {"cath", 2, 3, "Remaining leg, hypotenuse first"},
        {"sin", 1, 1, "Sine in degrees"},
        {"cos", 1, 1, "Cosine in degrees"},
        {"tan", 1, 1, "Tangent in degrees"},
        {"asin", 1, 1, "Inverse sine in degrees"},
        {"acos", 1, 1, "Inverse cosine in degrees"},
        {"atan", 1, 1, "Inverse tangent in degrees"},
        {"atan2", 2, 2, "Angle of (y, x) in degrees"},
        {"sinh", 1, 1, "Hyperbolic sine"},
        {"cosh", 1, 1, "Hyperbolic cosine"},
        {"tanh", 1, 1, "Hyperbolic tangent"},
        {"exp", 1, 1, "Exponential"},
        {"log", 1, 1, "Natural logarithm"},
        {"log10", 1, 1, "Base ten logarithm"},
        {"sum", 1, 512, "Total", true},
        {"average", 1, 512, "Arithmetic mean", true},
        {"count", 1, 512, "Numeric count", true},
        {"counter", 1, 1, "Spreadsheet progress toward a whole-number goal", false, true},
        {"counter_total", 1, 1, "Goal of a counter cell", false, true},
        {"counter_remaining", 1, 1, "Amount left to count", false, true},
        {"min", 1, 512, "Smallest value", true},
        {"max", 1, 512, "Largest value", true},
        {"stddev", 1, 512, "Sample standard deviation", true},
        {"median", 1, 512, "Middle value", true, true},
        {"counta", 1, 512, "Count nonempty", true, true},
        {"if", 3, 3, "Condition, true result, false result", false, true},
        {"iferror", 2, 2, "Value, fallback", false, true},
        {"and", 1, 512, "All true", false, true},
        {"or", 1, 512, "Any true", false, true},
        {"not", 1, 1, "Logical inverse", false, true},
        {"round_to", 2, 2, "Nearest positive increment", false, true},
        {"round_up_to", 2, 2, "Ceiling increment", false, true},
        {"round_down_to", 2, 2, "Floor increment", false, true}};
    return list;
}
const Function* function(std::string_view name) {
    std::string lower(name);
    for (char& c : lower)
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    if (lower == "avg")
        lower = "average";
    for (auto& f : functions())
        if (f.name == lower)
            return &f;
    return nullptr;
}
Quantity invokeFunction(std::string_view name, std::vector<Quantity>::iterator begin,
                        std::vector<Quantity>::iterator end) {
    using std::domain_error;
    int n = int(end - begin);
    if (name == "counter")
        throw domain_error("Use COUNTER as the entire formula in a spreadsheet cell");
    if (name == "count" || name == "counta")
        return {n};
    if (n == 0) {
        if (name == "sum")
            return {};
        throw domain_error("No numeric values");
    }
    auto a = *begin;
    auto compatible = [&](auto& q) {
        if (q.dim != a.dim)
            throw domain_error("Use compatible dimensions");
    };
    auto scalar = [](auto& q) {
        if (q.dim != Dimension{})
            throw domain_error("Expected dimensionless input");
    };
    if (name == "sqrt")
        return a.root();
    if (name == "negate" || name == "abs") {
        if (name == "negate" || a.value.compare(0) < 0)
            a.value = Number() - a.value;
        return a;
    }
    if (name == "and" || name == "or" || name == "not") {
        bool v = name == "and";
        for (auto it = begin; it != end; ++it) {
            scalar(*it);
            bool test = it->value.compare(0) != 0;
            v = name == "not" ? !test : name == "and" ? v && test : v || test;
        }
        return {int(v)};
    }
    if (name == "pow") {
        auto& b = begin[1];
        scalar(b);
        auto r = b.value.exact();
        if (!r || denominator(*r) != 1 || abs(*r) > 1024)
            throw domain_error("Expected integer exponent from -1024 to 1024");
        return a.power(r->convert_to<int>());
    }
    for (auto it = begin + 1; it != end; ++it)
        compatible(*it);
    if (name == "round" || name == "floor" || name == "ceil" || name == "trunc" ||
        name.starts_with("round_") || name == "mod") {
        auto u = unit(a.preferred == "ft-in" ? "in" : a.preferred);
        Number step = n == 2 ? begin[1].value : Number(u ? u->factor : Rational(1));
        if (name == "mod" && step.compare(0) < 0)
            step = Number() - step;
        if (step.compare(0) <= 0)
            throw domain_error(name == "mod" ? "Division by zero" : "Use a positive increment");
        auto mode = name == "round" || name == "round_to" ? Rounding::Nearest
                    : name == "ceil" || name == "round_up_to" ||
                            ((name == "trunc" || name == "mod") && a.value.compare(0) < 0)
                        ? Rounding::Up
                        : Rounding::Down;
        auto rounded = (a.value / step).rounded(mode) * step;
        a.value = name == "mod" ? a.value - rounded : rounded;
        return a;
    }
    if (name == "hypot" || name == "cath") {
        Number sum;
        for (auto it = begin; it != end; ++it) {
            if (it->value.compare(0) < 0)
                throw domain_error("Use nonnegative sides");
            auto square = it->value * it->value;
            sum = name == "cath" && it != begin ? sum - square : sum + square;
        }
        a.value = sum.root();
        return a;
    }
    if (name == "min" || name == "max" || name == "median") {
        auto less = [](auto& x, auto& y) { return x.value.compare(y.value) < 0; };
        if (name == "min")
            return *std::min_element(begin, end, less);
        if (name == "max")
            return *std::max_element(begin, end, less);
        std::sort(begin, end, less);
        a.value = (begin[n / 2].value + begin[(n - 1) / 2].value) / 2;
        return a;
    }
    if (name == "sum" || name == "average" || name == "stddev") {
        Number sum;
        for (auto it = begin; it != end; ++it)
            sum = sum + it->value;
        a.value = name == "sum" ? sum : sum / n;
        if (name == "stddev") {
            if (n < 2)
                throw domain_error("Sample deviation needs two values");
            Number squares;
            for (auto it = begin; it != end; ++it) {
                auto delta = it->value - a.value;
                squares = squares + delta * delta;
            }
            a.value = (squares / (n - 1)).root();
        }
        return a;
    }
    Decimal x = a.value.decimal();
    if (name == "cbrt") {
        auto third = [](int k) {
            if (k % 3)
                throw domain_error("Cube root needs unit powers divisible by three");
            return k / 3;
        };
        auto d = a.dim;
        a.dim = {third(d.length),  third(d.time),     third(d.mass),
                 third(d.current), third(d.currency), third(d.angle)};
        a.preferred.clear();
        Decimal root = pow(abs(x), Decimal(1) / 3);
        Number approx(x < 0 ? -root : root);
        auto near = approx.rounded(Rounding::Nearest);
        a.value = near.power(3).compare(a.value) == 0 ? near : approx;
        return a;
    }
    const Decimal degree = boost::math::constants::pi<Decimal>() / 180;
    auto angle = [](Decimal v) { return Quantity{Number(v), unit("deg")->dim, "deg"}; };
    if (name == "atan2") {
        if (x == 0 && !begin[1].value.compare(0))
            throw domain_error("Undefined angle at origin");
        return angle(atan2(x, begin[1].value.decimal()) / degree);
    }
    if (name == "sin" || name == "cos" || name == "tan") {
        if (a.dim != unit("deg")->dim)
            scalar(a);
        if (name == "tan" && fmod(abs(x), Decimal(180)) == 90)
            throw domain_error("Tangent undefined");
        x *= degree;
        if (name == "sin")
            return {Number(Decimal(sin(x)))};
        if (name == "cos")
            return {Number(Decimal(cos(x)))};
        return {Number(Decimal(tan(x)))};
    }
    scalar(a);
    if (name == "asin")
        return angle(asin(x) / degree);
    if (name == "acos")
        return angle(acos(x) / degree);
    if (name == "atan")
        return angle(atan(x) / degree);
    if (name == "sinh")
        return {Number(Decimal(sinh(x)))};
    if (name == "cosh")
        return {Number(Decimal(cosh(x)))};
    if (name == "tanh")
        return {Number(Decimal(tanh(x)))};
    if (name == "exp")
        return {Number(Decimal(exp(x)))};
    if (name == "log")
        return {Number(Decimal(log(x)))};
    if (name == "log10")
        return {Number(Decimal(log10(x)))};
    throw domain_error("#UNSUPPORTED! Unknown operation");
}
} // namespace thickmarks
