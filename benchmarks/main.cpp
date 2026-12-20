#include <chrono>
#include <iostream>
#include <thickmarks/scratchpad.hpp>
using namespace thickmarks;
template <typename F> void measure(const char* label, int n, F run) {
    using namespace std::chrono;
    size_t checksum = 0;
    for (int i = 0; i < 10; ++i)
        checksum += run(i);
    auto start = steady_clock::now();
    for (int i = 0; i < n; ++i)
        checksum += run(i);
    auto micros = duration<double, std::micro>(steady_clock::now() - start).count() / n;
    std::cout << label << " (" << n << " iterations): " << micros << " us/op [" << checksum
              << "]\n";
}
int main() {
    constexpr auto source = "(46\" - 3 1/2\") / 3";
    auto result = evaluate(source).value();
    auto energy = evaluate("120V*8A*40h").value();
    measure("Tokenization", 30000, [&](int) { return tokenize(source)->size(); });
    measure("Parse including lexing", 20000, [&](int) { return parse(source)->size(); });
    measure("Exact arithmetic", 50000, [&](int i) {
        Number n(i + 1);
        return (n / 7 * 7).compare(n) == 0;
    });
    measure("Convert kWh to MJ", 50000, [&](int) { return energy.in("MJ").compare(138) > 0; });
    auto inches = *result.in("in").exact();
    measure("Fraction formatting", 30000, [&](int) { return fractional(inches).size(); });
    measure("Spacing evaluation", 25000, [&](int) { return evaluate(source)->preferred.size(); });
    measure("Energy evaluation", 25000,
            [&](int) { return evaluate("120 V * 8 A * 40 hours")->preferred.size(); });
    std::string tail;
    for (int i = 1; i < 1000; ++i)
        tail += "\npart" + std::to_string(i) + " = (width - 3 1/2\") / 3";
    Scratchpad pad;
    measure("1000 lines, edit first", 100, [&](int i) {
        pad.update((i % 2 ? "width = 46\"" : "width = 47\"") + tail);
        return pad.lines().size();
    });
}
