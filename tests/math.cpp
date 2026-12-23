#include <algorithm>
#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <random>
#include <thickmarks/format.hpp>
using namespace thickmarks;
namespace {
Quantity calc(std::string s) {
    INFO(s);
    auto q = evaluate(s);
    if (!q)
        FAIL(q.error().message);
    return *q;
}
} // namespace
TEST_CASE("source spans and lexical aliases") {
    auto v = tokenize("5′ × 4.5e-2 # hi");
    REQUIRE(v);
    REQUIRE(v->size() == 5);
    CHECK(v->at(1).text == "'");
    CHECK(v->at(2).offset == 5);
    CHECK(v->at(3).text == "4.5e-2");
    CHECK(evaluate("5 + ?").error().offset == 4);
}
TEST_CASE("arithmetic and units") {
    const std::pair<std::string, std::string> examples[] = {
        {"2+3*4", "14"},
        {"(2+3)*4", "20"},
        {"2^3^2", "512"},
        {"-2^2", "-4"},
        {"(-2)^2", "4"},
        {"2(3+4)", "14"},
        {"−2 × +3 ÷ 2", "-3"},
        {"1/3+1/6", "0.5"},
        {"1 1/2 + 2 3/4", "4.25"},
        {"1.25e3", "1250"},
        {"1e-4", "0.0001"},
        {"1/7*7", "1"},
        {"sqrt(4/9)*3", "2"},
        {"abs(-7)", "7"},
        {"min(3,2,max(0,1))", "1"},
        {"floor(-1.1)+ceil(2.1)+round(-1.5)", "-1"},
        {"1 ft + 6 in", "18\""},
        {"1 m+25 cm", "1.25 m"},
        {"10 ft / 2 ft", "5"},
        {"5 ft * 3 ft", "15 ft²"},
        {"sqrt(144 ft²)", "12 ft"},
        {"120 V*8 A", "960 W"},
        {"120v * 8a * 40 hours", "38.4 kWh"},
        {"120 volts * 8 amps * 40 hours", "38.4 kWh"},
        {"120V*8A*40h", "38.4 kWh"},
        {"38.4 kWh to MJ", "138.24 MJ"},
        {"38.4 kWh * $0.14/kWh", "$5.376"},
        {"$12.50*3", "$37.5"},
        {"$0.14/kWh", "$0.14/kWh"},
        {"$12/ft to USD/in", "$1/in"},
        {"4 ft * ($3/ft)", "$12"},
        {"1 US gallon to in3", "231 in³"},
        {"1 FLOZ to mL", "29.5735295625 mL"},
        {"128 fluid ounces to gal", "1 gal"},
        {"1/2 fluid ounce to tablespoons", "1 tbsp"},
        {"1 cup to fluid ounces", "8 fl oz"},
        {"1 US gallon to quarts", "4 qt"},
        {"1 qt to pints", "2 pt"},
        {"1 pint to cups", "2 cup"},
        {"3 teaspoons to tbsp", "1 tbsp"},
        {"6 tsp to FLOZ", "1 fl oz"},
        {"1 US fluid ounce + 1 FL OZ", "2 fl oz"},
        {"$8/cup to USD/fl oz", "$1/fl oz"},
        {"1 ft/s to cm/s", "30.48 cm/s"},
        {"46\" * 18 1/2\"", "851 in²"},
        {"8 ft*3.5 in*1.5 in", "504 in³"},
        {"60 miles/2 hours", "30 mph"},
        {"46 in to mm", "1168.4 mm"},
        {"504 in^3 to boardfeet", "3.5 board ft"},
        {"5 ft 7 in to cm", "170.18 cm"},
        {"5′ 7⅜″", "5' 7 3/8\""},
        {"-5' 7\" to in", "-67\""},
        {"5 ft 7 3/8 in +14 1/2\"", "6' 9 7/8\""},
        {"46\"-2*1 1/2\"", "43\""},
        {"18 1/2\"-3/4\"", "17 3/4\""},
        {"23/32\"-1/8\"", "19/32\""},
        {"(46\" - 3 1/2\")/3", "14 1/6\""},
        {"0.6875 in", "11/16\""},
        {"25.4 mm to in", "1\""},
        {"1 board foot to cubic inches", "144 in³"},
        {"1 square foot to sq in", "144 in²"},
        {"1 kilowatt hour to J", "3600000 J"},
        {"1 gal to in³", "231 in³"},
        {"1 acre to ft2", "43560 ft²"},
        {"1 lb to oz", "16 oz"},
        {"1 day to minutes", "1440 min"},
        {"1 L to mL", "1000 mL"},
        {"(2^500+1)-2^500", "1"},
        {"0.1+0.2", "0.3"}};
    for (auto& [s, expected] : examples) {
        CAPTURE(s);
        auto q = calc(s);
        CHECK(q.value.exact() != nullptr);
        CHECK(format(q) == expected);
    }
    CHECK(calc("1 / (2 in)").dim == Dimension{-1});
    CHECK(format(calc("sqrt(2)")).starts_with("1.414213562373095"));
    CHECK_FALSE(calc("pi*e").value.exact());
    CHECK_FALSE(unit("mJ"));
}
TEST_CASE("liquid measures are volume choices and ounces alone measure mass") {
    const auto ids = conversions(Dimension{3});
    for (auto id : {"floz", "cup", "pt", "qt", "tbsp", "tsp"}) {
        CAPTURE(id);
        CHECK(std::ranges::find(ids, id) != ids.end());
    }
    CHECK_FALSE(evaluate("1 oz to fl oz"));
    CHECK_FALSE(evaluate("1 fluid ounce to ounces"));
}
TEST_CASE("US liquid aliases work in amounts and conversion targets") {
    for (const auto* spelling : {"fl oz", "Fl Oz", "Fl oz", "FL oz", "fl. oz.", "FL.OZ.", "fl oz.",
                                 "fluid oz", "fluid ounce", "fluid ounces", "FlOz"}) {
        DYNAMIC_SECTION(spelling) {
            auto name = std::string("US ") + spelling;
            CHECK(evaluate("1/2 " + name) == calc("0.5 FLOZ"));
            CHECK(evaluate("3 tsp to " + name) == calc("0.5 FLOZ"));
        }
    }
    for (const auto* id : {"gal", "qt", "pt", "cup", "floz", "tbsp", "tsp"}) {
        for (const auto& alias : unit(id)->aliases) {
            if (alias.starts_with("US") || alias == "usgal")
                continue;
            DYNAMIC_SECTION(alias) {
                CHECK(evaluate("1 US " + alias) == calc(std::string("1 ") + id));
            }
        }
    }
    auto tokens = tokenize("1 US fl. oz.5");
    REQUIRE(tokens);
    REQUIRE(tokens->size() == 4);
    CHECK(tokens->at(1).offset == 2);
    CHECK(tokens->at(1).length == 9);
    CHECK(tokens->at(2).text == ".5");
    CHECK_FALSE(evaluate("1 fl. oz.extra"));
    CHECK_FALSE(evaluate("1 fl. ounce"));
    CHECK_FALSE(evaluate("1 fl. oz.5"));
    CHECK_FALSE(evaluate("1 oz."));
    CHECK_FALSE(evaluate("1 fl. oz. + 1 oz"));
    CHECK_FALSE(evaluate("1 US oz"));
}
TEST_CASE("metric powers accept both spellings of their base units") {
    for (auto id : {"mm", "cm", "m", "km"}) {
        for (const auto& alias : unit(id)->aliases) {
            DYNAMIC_SECTION(alias) {
                CHECK(evaluate("1 cubic " + alias) == calc("1 " + alias + "³"));
                CHECK(evaluate("1 square " + alias) == calc("1 " + alias + "²"));
            }
        }
    }
}
TEST_CASE("square and cubic prefixes work with names and symbols") {
    CHECK(evaluate("1L to cubic cm") == calc("1000 cm³"));
    CHECK(evaluate("1 square ft to in²") == calc("144 in²"));
    CHECK(evaluate("1 sq inch") == calc("1 in²"));
    CHECK(evaluate("1 cu foot") == calc("1 ft³"));
    CHECK(evaluate("1 cu feet to cu inches") == calc("1728 in³"));
    CHECK(evaluate("1 cu. ft. to cu. in.") == calc("1728 in³"));
    CHECK(evaluate("1 sq. ft. to in²") == calc("144 in²"));
    CHECK_FALSE(evaluate("1 cu. gallon"));
    CHECK_FALSE(evaluate("1 sq gallon"));
}
TEST_CASE("pasted spaces and fraction slashes retain byte offsets") {
    CHECK(evaluate("1\u00a01⁄2\u202fft to in") == calc("18 in"));
    CHECK(evaluate("1⁄2\u2009US\u202ffl.\u00a0oz. to tsp") == calc("3 tsp"));
    CHECK(evaluate("3\u202fsquare\u2009ft to sq\u00a0in") == calc("432 in²"));
    auto tokens = tokenize("1⁄2\u202fUS\u00a0fluid\u2009ounces");
    REQUIRE(tokens);
    REQUIRE(tokens->size() == 5);
    CHECK(tokens->at(1).text == "/");
    CHECK(tokens->at(1).length == 3);
    CHECK(tokens->at(3).offset == 8);
    CHECK(tokens->at(3).length == 18);
}
TEST_CASE("zero denominators in measured fractions identify the invalid denominator") {
    for (std::string input : {"1/0 fl oz", "1 1/0 cups", "5 ft 1/0 in", "1/0.0 gal"}) {
        CAPTURE(input);
        auto result = evaluate(input);
        REQUIRE_FALSE(result);
        CHECK(result.error().message == "Division by zero");
        CHECK(result.error().offset == input.find('0'));
        CHECK(result.error().length == (input.contains("0.0") ? 3 : 1));
    }
}
TEST_CASE("liquid arithmetic preserves exact prices, fractions and dimensions") {
    CHECK(evaluate("1 fl oz + .5 qt") == calc("17 fl oz"));
    CHECK(evaluate("1 fl. oz. + .5 qt") == calc("17 fl oz"));
    CHECK(evaluate("1 mL to cubic centimetres") == calc("1 cm³"));
    CHECK(evaluate("-1½ cups to tablespoons") == calc("-24 tbsp"));
    CHECK(evaluate("1 US gallon / 128 fl oz") == calc("1"));
    CHECK(evaluate("1 fluid ounce - 2 tbsp") == calc("0 fl oz"));
    CHECK(evaluate("1/2 cup * ($3/2/cup)") == calc("$0.75"));
    CHECK(evaluate("$1/3 US fluid ounces to USD/cup") == calc("$8/3/cup"));
    CHECK_FALSE(evaluate("1 fl oz + 1 oz"));
    CHECK_FALSE(evaluate("1 cup / 0 tbsp"));
    for (auto input : {"-1 L to fl oz", "-$1/3/fl oz", "1 mL / 3 hours"}) {
        CAPTURE(input);
        auto q = calc(input);
        auto pasted = calc(format(q));
        CHECK(pasted.dim == q.dim);
        CHECK(pasted.value.exact());
        CHECK(pasted.value.compare(q.value) == 0);
    }
}
TEST_CASE("metric prefixes and elapsed time preserve exact scales") {
    CHECK(calc("1 dL") == calc("10 centilitres to dL"));
    CHECK(calc("1 cc") == calc("1 milliliter to cm3"));
    CHECK(calc("0.5 g to mg") == calc("500 milligrams"));
    CHECK(calc("1 week to hours") == calc("168 h"));
    CHECK(calc("0.1 s to ms") == calc("100 milliseconds"));
    CHECK(calc("12 V * 500 mA") == calc("6 W"));
    CHECK(calc("1 kV to mV") == calc("1000000 millivolts"));
    CHECK(calc("1 MW to mW") == calc("1000000000 mW"));
    CHECK(calc("1 megawatt hour to kWh") == calc("1000 kWh"));
    CHECK(calc("2 mW * 1 h 30 min to mWh") == calc("3 milliwatt hours"));
    CHECK(calc("250 mA * 2 h") == calc("500 milliamp hours"));
    CHECK(calc("2000 mAh * 3.7 V") == calc("7.4 Wh"));
    CHECK(calc("2 kW h to watt-hours") == calc("2000 Wh"));
    CHECK(calc("2 amp-hours to mAh") == calc("2000 mAh"));
    CHECK_FALSE(evaluate("1 watt - hour"));
    CHECK_FALSE(evaluate("1 Ah to Wh"));
}

TEST_CASE("mixed times and weights attach before signs and products") {
    CHECK(calc("1 h 2 min 3 s to s") == calc("3723 s"));
    CHECK(calc("-1 hour 30 minutes") == calc("-1.5 h"));
    CHECK(calc("60 mph * 1 h 30 min to miles") == calc("90 mi"));
    CHECK(calc("2 lb 4 1/2 oz to oz") == calc("36.5 oz"));
    CHECK(calc("1 day 12 hours to minutes") == calc("2160 min"));
    CHECK(calc("1 min 500 ms to s") == calc("60.5 s"));
    CHECK(calc("1 kg 250 g to g") == calc("1250 g"));
    CHECK(calc("1 m 5 cm 2 mm to mm") == calc("1052 mm"));
    CHECK(calc("1 L 250 mL to cL") == calc("125 cL"));
    CHECK(calc("-1 cup 2 tbsp to fl oz") == calc("-9 fl oz"));
    CHECK_FALSE(evaluate("1 cup 2 cups"));
    CHECK_FALSE(evaluate("1 mL 2 L"));
    CHECK_FALSE(evaluate("1 ft 2 cm"));
    CHECK_FALSE(evaluate("1 h 30"));
    CHECK_FALSE(evaluate("1 h 30 oz"));
    CHECK_FALSE(evaluate("2 lb 3 fl oz"));
    CHECK_FALSE(evaluate("2 ft 3 in^2"));
}

TEST_CASE("rates accept per and preserve the units of dispensed liquid") {
    CHECK(calc("1 US gallon per minute to L/min") == calc("3.785411784 L/min"));
    CHECK(calc("1 gpm to fl oz per minute") == calc("128 fl oz/min"));
    CHECK(calc("3.785411784 L/min to GPM") == calc("1 gal/min"));
    CHECK(calc("1 L/min to mL/s") == calc("50/3 mL/s"));
    CHECK(calc("1 cfm to L/min") == calc("28.316846592 L/min"));
    CHECK(calc("3600 L/h to cubic metres per second") == calc("0.001 m³/s"));
    CHECK(calc("2 gpm * 30 s") == calc("1 gal"));
    CHECK(calc("30 seconds * 2 LPM") == calc("1 L"));
    CHECK(calc("60 miles per hour to feet per second") == calc("88 ft/s"));
    CHECK(calc("$3 per gallon * 2 quarts") == calc("$1.5"));
    CHECK(calc("$1/3 per cup * 3 cups") == calc("$1"));
    CHECK(evaluate("2 per", {{"per", calc("4")}}) == calc("8"));
    CHECK_FALSE(evaluate("1 gpm to mph"));
    CHECK(calc("1 gal per 2 minutes") == calc("0.5 gpm"));
    CHECK_FALSE(evaluate("1 gal per"));
}

TEST_CASE("exact powers of ten at the literal limit can be pasted back") {
    for (auto input : {"2 * 1e1024", "-1e1024", "1e-1024", "1e1024 / 3", "1e-1024 L", "2e1024 mL",
                       "$1e1024", "1e1024 / 7 cups"}) {
        CAPTURE(input);
        auto expected = calc(input);
        auto displayed = format(expected);
        CAPTURE(displayed);
        CHECK(evaluate(displayed) == expected);
    }
    CHECK(format(calc("2 * 1e1024")) == "2e1024");
    CHECK(format(calc("1e1023")) == "1" + std::string(1023, '0'));
}
TEST_CASE("malformed and resource limits") {
    for (auto s : {"",         "(2",          "2 3",        "1..2",          "2+",
                   "5' 6",     "1/0",         "1/0\"",      "2 3/2",         "1e+",
                   "1e99999",  "sqrt(-1)",    "sqrt(2 ft)", "2 in+1 second", "3 in to V",
                   "2^1025",   "(2^1024)^10", "in^100",     "1 foo",         "max()",
                   "abs(1,2)", "1 to",        "0^-2",       "m s",           "6/2(1+2)"}) {
        CAPTURE(s);
        CHECK_FALSE(evaluate(s));
    }
    CHECK_FALSE(evaluate(std::string(100, '-') + "1"));
    CHECK_FALSE(tokenize(std::string(4097, '1')));
    CHECK_FALSE(tokenize(std::string(600, '+')));
}
TEST_CASE("every graduation and all rounding settings") {
    for (int i = 0; i <= 120 * 64; ++i) {
        Rational n(i, 64);
        auto q = calc(fractional(n));
        REQUIRE(*q.in("in").exact() == n);
        for (int d = 2; d <= 64; d *= 2) {
            int step = 64 / d;
            for (auto mode : {Rounding::Nearest, Rounding::Down, Rounding::Up}) {
                int bias = mode == Rounding::Down ? 0 : mode == Rounding::Up ? step - 1 : step / 2;
                auto t = tape(q, d, mode);
                REQUIRE(*t.mark.exact() == Rational((i + bias) / step, d));
                if (mode == Rounding::Nearest)
                    REQUIRE(abs(*t.difference.exact()) <= Rational(1, 2 * d));
            }
        }
    }
}
TEST_CASE("approximate lengths round to an exact zero tape mark") {
    for (auto expression : {"0sqrt(2)\"*1", "sqrt(2) in / 100", "-sqrt(2) in / 100"}) {
        CAPTURE(expression);
        auto q = calc(expression);
        REQUIRE_FALSE(q.value.exact());
        auto t = tape(q);
        REQUIRE(t.mark.exact());
        CHECK(*t.mark.exact() == 0);
        CHECK((t.inches + t.difference).compare(0) == 0);
    }
    auto small = calc("sqrt(2) in / 100");
    CHECK(*tape(small, 16, Rounding::Down).mark.exact() == 0);
    CHECK(*tape(small, 16, Rounding::Up).mark.exact() == Rational(1, 16));
}
TEST_CASE("signed boundaries and carry") {
    for (int d = 2; d <= 64; d *= 2)
        for (int sign : {-1, 1})
            for (int whole : {1, 12})
                for (int delta : {-1, 0, 1}) {
                    Rational n =
                        sign * (Rational(whole) - Rational(1, 2 * d) + Rational(delta, 1024));
                    auto q = calc(fractional(n, true));
                    Rational target = sign * (Rational(whole) - Rational(delta < 0 ? 1 : 0, d));
                    REQUIRE(*tape(q, d).mark.exact() == target);
                    CHECK(*tape(q, d, Rounding::Down).mark.exact() <= n);
                    CHECK(*tape(q, d, Rounding::Up).mark.exact() >= n);
                }
    CHECK(fractional(12, true) == "1'");
    CHECK(fractional(Rational(-14, 8)) == "-1 3/4\"");
    auto t = tape(calc("42.5 in / 3"));
    CHECK(fractional(*t.difference.exact()) == "1/48\"");
}
TEST_CASE("deterministic rational and dimensional round trips") {
    std::mt19937 rng(83252);
    for (int i = 0; i < 400; ++i) {
        Rational n(int(rng() % 10000) - 5000, 1 + rng() % 500), b(1 + rng() % 100, 1 + rng() % 500);
        Number x(n), y(b);
        CHECK(((x + y) - y).compare(x) == 0);
        CHECK((x * y / y).compare(x) == 0);
        CHECK(*calc(fractional(n, i % 2)).in("in").exact() == n);
        auto& u = units()[rng() % units().size()];
        Quantity a{x, u.dim, u.id}, factor{y, {1}, "in"};
        auto r = a.product(factor).product(factor, true);
        CHECK(r.dim == a.dim);
        CHECK(r.value.compare(x) == 0);
        for (auto& target : units())
            if (target.dim == a.dim)
                CHECK((a.in(target.id) * Number(target.factor)).compare(x) == 0);
    }
}

TEST_CASE("all declared conversions are compatible and have positive exact scales") {
    for (const auto& u : units()) {
        CAPTURE(u.id);
        REQUIRE(u.factor > 0);
        REQUIRE(unit(u.id) == &u);
        for (const auto& alias : u.aliases)
            CHECK(unit(alias) == &u);
        Quantity source{Rational(7, 11), u.dim, u.id};
        auto copied = format(source);
        CAPTURE(copied);
        auto pasted = calc(copied);
        CHECK(pasted.dim == source.dim);
        CHECK(pasted.value.compare(source.value) == 0);
        for (auto id : conversions(u.dim)) {
            CAPTURE(id);
            CHECK_NOTHROW(format(source, id));
            if (id == "ft-in" || id == "decimal-in")
                id = "in";
            auto target = unit(id);
            REQUIRE(target);
            CHECK(target->dim == u.dim);
            CHECK((source.in(id)*Number(target->factor)).compare(source.value) == 0);
        }
    }
    CHECK_THROWS_AS(format(calc("1 ft"), "V"), std::domain_error);
    CHECK_THROWS_AS(tape(calc("1 ft"), 3), std::domain_error);
}

TEST_CASE("measured fractions accept every numeric literal spelling") {
    for (auto input : {"1/2 in", "1.0/2 in", "1 / 2.0 in", "1e0/2 in", ".5/1e0\"", "5e-1/1.0 in"}) {
        CAPTURE(input);
        CHECK(calc(input) == calc("0.5 in"));
    }
    CHECK(calc("1.0 / (2.0 in)").dim == Dimension{-1});
    CHECK(calc("$2.50 / 2 ft") == calc("$1.25/ft"));
    CHECK(calc("2min(3,4)") == calc("6"));
    CHECK(calc("2 min(4)") == calc("8"));
    CHECK(calc("2 min") == calc("120 s to min"));
    CHECK_FALSE(evaluate("1/2 min(4)"));
}

TEST_CASE("a dollar amount divided by a measured quantity is a unit price") {
    for (auto input : {"$39.00/5 gallons", "$39/5 gallons", "$39/5gal", "$39 / 5.0 gal",
                       "$39/(5 gallons)", "39 USD / 5 gallons", "$39 per 5 gallons"}) {
        CAPTURE(input);
        auto price = calc(input);
        CHECK(format(price) == "$7.8/gal");
        CHECK(price.product(calc("5 gal")) == calc("$39"));
    }
    CHECK(calc("39/5 gallons") == calc("7.8 gal"));
    CHECK(calc("$39/5 gallons to USD/fl oz") == calc("$0.0609375/fl oz"));
}

TEST_CASE("a parsed program can be rebound without leaking prior values") {
    auto program = parse("radius^2 * 2");
    REQUIRE(program);
    Variables env{{"radius", calc("3 ft")}};
    CHECK(format(evaluate(*program, env).value()) == "18 ft²");
    env["radius"] = calc("4 cm");
    CHECK(format(evaluate(*program, env).value()) == "32 cm²");
    auto missing = evaluate(*program);
    REQUIRE_FALSE(missing);
    CHECK(missing.error().offset == 0);
    CHECK(missing.error().length == 6);
}
