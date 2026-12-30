#pragma once
#include "number.hpp"
#include <array>
#include <expected>
#include <functional>
#include <map>
#include <vector>
namespace thickmarks {
struct Error {
    size_t offset = 0, length = 0;
    std::string message;
};
template <class T> using Result = std::expected<T, Error>;
struct Dimension {
    int length = 0, time = 0, mass = 0, current = 0, currency = 0, angle = 0;
    bool operator==(const Dimension&) const = default;
    Dimension scale(int) const;
    Dimension operator+(Dimension) const;
    Dimension root() const;
};
struct Unit {
    std::string id, symbol, category;
    Dimension dim;
    Rational factor;
    std::vector<std::string> aliases;
};
const std::vector<Unit>& units();
const Unit* unit(std::string_view name);
struct Quantity {
    Number value;
    Dimension dim{};
    std::string preferred;
    Number in(std::string_view id) const;
    Quantity product(const Quantity&, bool divide = false) const;
    Quantity sum(const Quantity&, bool subtract = false) const;
    Quantity power(int) const;
    Quantity root() const;
    bool operator==(const Quantity& b) const {
        return dim == b.dim && preferred == b.preferred &&
               bool(value.exact()) == bool(b.value.exact()) && value.compare(b.value) == 0;
    }
};
using Variables = std::map<std::string, Quantity, std::less<>>;
struct Token {
    enum Kind { Num, Vulgar, Name, Op, End, CounterTotal, CounterRemaining } kind;
    std::string text;
    size_t offset, length;
};
Result<std::vector<Token>> tokenize(std::string_view text);
struct Function {
    std::string_view name;
    int minimum, maximum;
    std::string_view help;
    bool aggregate = false, extension = false;
};
const std::vector<Function>& functions();
const Function* function(std::string_view);
Quantity invokeFunction(std::string_view, std::vector<Quantity>::iterator,
                        std::vector<Quantity>::iterator);
struct Instruction {
    enum Code {
        Push,
        Load,
        Combine,
        Call,
        Convert,
        Branch,
        Jump,
        Guard,
        Success,
        Begin,
        Gather,
        Aggregate
    } code;
    Token token;
    int arity = 0;
    Quantity literal{};
    size_t target = 0;
};
using Program = std::vector<Instruction>;
Result<Program> parse(std::string_view text);
using Resolver = std::function<Result<Quantity>(const Token&)>;
using Gatherer = std::function<Result<std::vector<Quantity>>(const Token&, bool)>;
Result<Quantity> evaluate(const Program&, const Variables& vars = {}, const Resolver& resolve = {},
                          const Gatherer& gather = {});
Result<Quantity> evaluate(std::string_view, const Variables& vars = {});
} // namespace thickmarks
