# Using the core

The library requires C++23 with std::expected and Boost.Multiprecision. In a parent project using the vcpkg toolchain, add boost-multiprecision and glaze to the parent's manifest. For an engine-only embed, set the following before including ThickMarks. BUILD_TESTING is shared with the parent project, so enable it and provide Catch2 v3 if the parent needs it.

```cmake
set(THICKMARKS_APP OFF CACHE BOOL "")
set(BUILD_TESTING OFF CACHE BOOL "")
add_subdirectory(external/ThickMarks)
target_link_libraries(my_program PRIVATE thickmarks_core)
```

```cpp
#include <thickmarks/scratchpad.hpp>
#include <iostream>
int main() {
    auto result = thickmarks::evaluate(R"(5' 7 3/8" to cm)");
    if (!result) {
        std::cerr << result.error().offset << " " << result.error().message;
        return 1;
    }
    std::cout << thickmarks::format(*result) << '\n';
    auto reading = thickmarks::tape(*result, 16);
    std::cout << thickmarks::fractional(*reading.mark.exact()) << '\n';
}
```

The evaluator returns expected values. Token and error spans use zero-based UTF-8 byte offsets and lengths. Lower-level arithmetic and display helpers may throw std::domain_error on bad dimensions, invalid increments, or growth limits. Validate target units with conversions() before offering them. Number::exact() returns a borrowed pointer, null for approximate values. Keep the Number alive while using the pointer.

## Language

The scanner accepts ASCII identifiers, dot decimals, scientific notation, straight inch and foot quotes, primes, vulgar fractions, π, ×, ·, ÷ and −. Pasted measurements can use the fraction slash (⁄), nonbreaking spaces, narrow nonbreaking spaces and thin spaces. A # starts a comment except for a deleted #REF! operand. A scratchpad recognizes assignments before parsing the right-hand side. The [function matrix](expression-compatibility.md) covers comparisons, conditional branches, semicolon separators, and the extended registry. Simplified arithmetic grammar follows.

```text
line       = [identifier "="] [expression] ["#" comment]
expression = sum ["to" unit {("*" | "/" | "per") unit}]
sum        = product {("+" | "-") product}
product    = unary {("*" | "/" | "per" | juxtaposition) unary}
unary      = ("+" | "-") unary | power
power      = primary ["^" unary]
primary    = amount [unit {amount smaller-unit}] | "$" amount | unit
           | identifier | constant | call | "(" sum ")"
amount     = number | vulgar | integer vulgar | integer integer "/" integer
           | number "/" number     (before a unit)
number     = (digits ["." [digits]] | "." digits) [("e" | "E") ["+" | "-"] digits]
unit       = registered-name ["²" | "³" | "^" ["-"] integer]
call       = function "(" sum {"," sum} ")"
identifier = (letter | "_") {letter | "_" | digit}
```

A definition requires a nonempty right-hand side. Arithmetic powers associate right, so 2^3^2 is 512. Unary signs bind below powers, so -2^2 is -4. Other binary operators associate left. Powers require exact dimensionless integers. Use sqrt for square roots. Parenthesize a whole quantity to exponentiate its number too. For example, 3 ft^2 denotes three square feet whereas (3 ft)^2 denotes nine.

A unit attaches to its numeric amount before multiplication and division. Thus 1/2 in, 1.0 / 2.0 in and 1e0 / 2 in are all half an inch. A leading dollar sign already specifies USD, so $2.50 / 2 ft is a price per foot. Write 1 / (2 in) for inverse length. An ordinary bare slash is division. A mixed fraction requires a proper fractional part. The sign in -5' 7" applies to all 67 inches. Adjacent numbers otherwise fail. Juxtaposition before a name or opening parenthesis implies multiplication at product precedence, as in 2pi, 3x or 2(3+4). Consecutive names require an operator except for registered phrases such as square feet. After division use parentheses or an explicit product instead of 6/2(1+2).

Variable names are case-sensitive. Unit aliases, pi, e, to and the original seven function names are reserved. Calls are case-insensitive. min means minutes as a unit and minimum in min(...), including implicit products such as 2min(3,4). min and max accept one or more compatible arguments. sqrt, abs, floor, ceil and round take one. Numeric rounding functions operate in the preferred unit, using inches for feet-and-inches and base units for unlabelled dimensions. Conversions are final, and the target must resolve to a registered scale, including mi/h, km/h, ft/s, m/s and USD per unit. Currency is USD only.

Liquid measures use US customary units. One gallon equals 4 quarts, 8 pints, 16 cups or 128 fluid ounces. One fluid ounce equals 2 tablespoons or 6 teaspoons. Use `fl oz`, `fl. oz.`, `floz`, `FL OZ`, `FLOZ`, `fluid ounce` or `fluid ounces` for volume. You can prefix these liquid units with `US`, as in `1 US fluid ounce to US tbsp`. Plain `oz` and `ounces` measure mass.

Use `square` or `sq` for areas and `cubic` or `cu` for volumes with either length names or symbols, as in `1 square ft to sq inches`. Dotted forms such as `cu. ft.` also work. Metric lengths, areas and volumes accept both American and British spellings. For example, `1 mL to cubic centimetres` and `1 mL to cubic centimeters` both give `1 cm³`. The alias `cc` means cm³.

Mixed measurements combine amounts in descending unit order from one of the following groups. You can skip intermediate units. A sign or multiplier applies to the entire group, so `-1 cup 2 tbsp to fl oz` gives `-9 fl oz` and `60 mph * 1 h 15 min to miles` gives `75 mi`. Use explicit addition to mix systems.

- ft, in
- km, m, cm, mm
- lb, oz
- kg, g, mg
- wk, d, h, min, s, ms
- L, dL, cL, mL
- gal, qt, pt, cup, fl oz, tbsp, tsp

Use `per` like division before a unit or measured amount. For example, `$6 per 2 cups to USD/fl oz` gives `$0.375/fl oz`. Registered flows use gal, L, mL, fl oz, cup, ft³ or m³ per second, minute or hour. `1 GPM to L/min` gives `3.785411784 L/min`.

Electrical units distinguish milli from mega. For example, `mW` means milliwatts and `MW` means megawatts. Amp-hours measure charge. Multiplying by voltage yields energy, as in `2000 mAh * 3.7 V` for `7.4 Wh`. Both `kilowatt hours` and `kilowatt-hours` mean kWh.

## Evaluation and bounds

The Pratt parser emits a postfix instruction sequence with source tokens. Literals are evaluated once during parsing. Evaluation uses a value stack and a read-only variable map. Decimal digits and powers of ten construct cpp_rational directly. Perfect squares of numerator and denominator stay rational. Irrational roots and constants use cpp_dec_float_50, and operations involving them generally propagate approximation. Exact decimal displays fall back to a fraction after 32 places. Decimal previews truncate after 14 places and append an ellipsis if needed. Approximate numbers are displayed to 24 significant digits. Copy exact results for reuse.

Limits include 4096 UTF-8 bytes per expression, 512 tokens, parser depth 64, 1024 characters per number, exponent magnitude 1024, unit powers up to 64, and 8192 bits per rational component. Nonzero approximate values are bounded to magnitudes from 1e-2400 to 1e2400. Intermediate results must also fit. Oversized integers with enough trailing zeros use exact scientific notation when that fits the input limits. For example, `2 * 1e1024` displays as `2e1024`. Very large results and tape readings can still exceed the input limits. Desktop documents are intended for up to 4 MiB and 10,000 lines.

Dimension stores integer powers of length, time, mass, electric current and USD in that order. Multiplication adds exponents, division subtracts and roots require even exponents. The registry in core/src/units.cpp stores exact scale factors relative to m, s, kg, A and USD. A quantity carries a base magnitude, dimension vector and independent preferred unit. The display policy uses input units, familiar derived units and magnitude thresholds. One inch is exactly 127/5000 m. One board foot is 144 cubic inches. One US gallon is 231 cubic inches. V × A uses the idealized watts relationship. Actual AC real power may require a power factor.

Tape rounding multiplies the inch value by the selected denominator, rounds to an integer, then divides by that denominator. Nearest ties go away from zero, down uses floor, up uses ceiling. Difference is mark minus calculated value. Fractional display splits the absolute magnitude after rounding and emits one leading sign. The ruler translates the selected graduation to the viewport center. Only local offsets become screen coordinates. It is a visual guide, never a calibrated physical scale.

## Scratchpad and desktop

Scratchpad::update caches programs and parse errors keyed by line text. It reuses the unchanged prefix, rebuilding bindings in sequence and reevaluating from the first changed line. Reassignment reads the prior environment. Invalid definitions remove the name immediately. Comments and blank lines have no result. An optional cancellation callback stops a revision without publishing partial results or retaining newly parsed programs. Each revision budgets 8 MiB for cached entry storage, source keys and instruction slots, excluding allocator overhead and variable-size numeric or string payloads. Additional lines still evaluate without retaining their programs.

The desktop bridge schedules work on one Qt worker and publishes results only for the latest revision. Qt stays outside core. The editor uses a plain TextEdit, no line wrapping, and maps visible gutter rows to text positions in UTF-16. Preferences and window geometry use Qt settings. The application data directory holds recent paths and a debounced recovery file with a single-writer lock. Recovery opens as an unnamed document. Save uses QSaveFile. Markdown export is separate from source storage, retains comments and original results and adds the active conversion plus labelled tape readings.
