#include <stdexcept>
#include <thickmarks/number.hpp>
namespace thickmarks {
namespace mp = boost::multiprecision;
using std::domain_error;
Number::Number(Rational x) : value(std::move(x)) {
    auto check = [](Integer v) {
        if (v != 0 && mp::msb(abs(v)) >= 8192)
            throw domain_error("Number exceeds 8192 bits");
    };
    check(numerator(*exact()));
    check(denominator(*exact()));
}
Number::Number(Decimal x) : value(x) {
    if (!mp::isfinite(x) || abs(x) > Decimal("1e2400") || (x != 0 && abs(x) < Decimal("1e-2400")))
        throw domain_error("Decimal outside supported range");
}
Number Number::literal(std::string s) {
    if (s.size() > 1024)
        throw domain_error("Literal too long");
    int scale = 0;
    auto pos = s.find_first_of("eE");
    if (pos != s.npos) {
        auto exp = s.substr(pos + 1);
        if (exp.size() > 5 || std::abs(scale = std::stoi(exp)) > 1024)
            throw domain_error("Exponent exceeds 1024");
        s.resize(pos);
    }
    pos = s.find('.');
    if (pos != s.npos) {
        scale -= int(s.size() - pos - 1);
        s.erase(pos, 1);
    }
    Integer n = 0;
    for (char c : s) {
        if (c < '0' || c > '9')
            throw domain_error("Invalid digit");
        n *= 10;
        n += c - '0';
    }
    Integer factor = mp::pow(Integer(10), unsigned(std::abs(scale)));
    return scale < 0 ? Rational(n, factor) : Rational(n * factor);
}
Decimal Number::decimal() const {
    return exact() ? exact()->convert_to<Decimal>() : std::get<Decimal>(value);
}
int Number::compare(const Number& b) const {
    if (exact() && b.exact())
        return exact()->compare(*b.exact());
    return decimal().compare(b.decimal());
}
Number operator+(const Number& a, const Number& b) {
    if (a.exact() && b.exact())
        return Rational(*a.exact() + *b.exact());
    return Number(Decimal(a.decimal() + b.decimal()));
}
Number operator-(const Number& a, const Number& b) {
    if (a.exact() && b.exact())
        return Rational(*a.exact() - *b.exact());
    return Number(Decimal(a.decimal() - b.decimal()));
}
Number operator*(const Number& a, const Number& b) {
    if (a.exact() && b.exact())
        return Rational(*a.exact() * *b.exact());
    return Number(Decimal(a.decimal() * b.decimal()));
}
Number operator/(const Number& a, const Number& b) {
    if (!b.compare(0))
        throw domain_error("Division by zero");
    if (a.exact() && b.exact())
        return Rational(*a.exact() / *b.exact());
    return Number(Decimal(a.decimal() / b.decimal()));
}
Number Number::power(int n) const {
    if (n < -1024 || n > 1024)
        throw domain_error("Exponent exceeds 1024");
    if (n < 0)
        return Number(1) / power(-n);
    Number product(1), base = *this;
    while (n) {
        if (n & 1)
            product = product * base;
        n /= 2;
        if (n)
            base = base * base;
    }
    return product;
}
Number Number::root() const {
    if (compare(0) < 0)
        throw domain_error("Square root requires a nonnegative value");
    if (auto r = exact()) {
        Integer a = numerator(*r), b = denominator(*r), x = sqrt(a), y = sqrt(b);
        if (x * x == a && y * y == b)
            return Rational(x, y);
    }
    return Number(Decimal(sqrt(decimal())));
}
Number Number::rounded(Rounding mode) const {
    if (auto r = exact()) {
        Integer a = numerator(*r), b = denominator(*r), n = a / b, rem = a % b;
        if ((mode == Rounding::Down && rem < 0) || (mode == Rounding::Up && rem > 0) ||
            (mode == Rounding::Nearest && 2 * abs(rem) >= b))
            n += a < 0 ? -1 : 1;
        return Rational(n);
    }
    auto d = decimal();
    if (mode == Rounding::Down)
        return Number(Decimal(floor(d)));
    if (mode == Rounding::Up)
        return Number(Decimal(ceil(d)));
    return Number(Decimal(round(d)));
}
std::string Number::str(bool decimalOnly) const {
    if (!exact())
        return decimal().str(24, std::ios_base::fmtflags(0));
    auto& r = *exact();
    Integer n = abs(numerator(r)), d = denominator(r);
    std::string out = (r < 0 ? "-" : "") + Integer(n / d).str();
    n %= d;
    if (n == 0)
        return out;
    out += '.';
    for (int i = 0; i < (decimalOnly ? 14 : 32); ++i) {
        n *= 10;
        out += char('0' + (n / d).convert_to<int>());
        n %= d;
        if (!n)
            return out;
    }
    return decimalOnly ? out + "…" : r.str();
}
} // namespace thickmarks
