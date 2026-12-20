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
