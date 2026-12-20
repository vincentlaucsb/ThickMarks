#pragma once
#include <boost/multiprecision/cpp_dec_float.hpp>
#include <boost/multiprecision/cpp_int.hpp>
#include <string>
#include <variant>
namespace thickmarks {
using Integer = boost::multiprecision::cpp_int;
using Rational = boost::multiprecision::cpp_rational;
using Decimal = boost::multiprecision::cpp_dec_float_50;
enum class Rounding { Nearest, Down, Up };
class Number {
    std::variant<Rational, Decimal> value;

  public:
    Number(int x = 0) : value(Rational(x)) {}
    Number(Rational x);
    explicit Number(Decimal x);
    static Number literal(std::string s);
    const Rational* exact() const {
        return std::get_if<Rational>(&value);
    }
    Decimal decimal() const;
    int compare(const Number&) const;
    Number power(int n) const;
    Number root() const;
    Number rounded(Rounding) const;
    std::string str(bool decimalOnly = false) const;
    friend Number operator+(const Number&, const Number&);
    friend Number operator-(const Number&, const Number&);
    friend Number operator*(const Number&, const Number&);
    friend Number operator/(const Number&, const Number&);
};
} // namespace thickmarks
