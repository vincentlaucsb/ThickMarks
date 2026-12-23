#include <catch2/catch_test_macros.hpp>
#include <random>
#include <thickmarks/scratchpad.hpp>
using namespace thickmarks;
TEST_CASE("workshop workflows") {
    Scratchpad pad;
    auto result = [&](int i) { return format(pad.lines().at(i).result.value().value()); };
    std::string tail =
        "a\nduration=40 hours\nenergy=voltage*current*duration\ncost=energy*$0.14/kWh";
    pad.update("voltage=120v\ncurrent=8" + tail);
    CHECK(result(3) == "38.4 kWh");
    CHECK(result(4) == "$5.376");
    CHECK(format(**pad.lines()[3].result, "MJ") == "138.24 MJ");
    pad.update("voltage=120v\ncurrent=10" + tail);
    CHECK(result(3) == "48 kWh");
    CHECK(result(4) == "$6.72");
    pad.update("width=46\"\nallowance=3 1/2\"\nspacing=(width-allowance)/3\nspacing*3+allowance");
    CHECK(result(2) == "14 1/6\"");
    CHECK(result(3) == "46\"");
    pad.update("opening=18 "
               "1/2\"\nslides=1/2\"\nplywood=23/"
               "32\"\ndrawerWidth=opening-2*slides\ninsideWidth=drawerWidth-2*plywood");
    CHECK(result(3) == "17 1/2\"");
    CHECK(result(4) == "16 1/16\"");
}
TEST_CASE("bad reassignments invalidate old values locally") {
    Scratchpad p;
    p.update("# notes\n\nx=3 # ok\nx=x+2\nx=?\nx+1\n2*4\nx=5\nx");
    auto& l = p.lines();
    CHECK_FALSE(l[0].result);
    CHECK_FALSE(l[1].result);
    CHECK(format(**l[3].result) == "5");
    CHECK(l[4].result->error().offset == 2);
    CHECK_FALSE(*l[5].result);
    CHECK(format(**l[6].result) == "8");
    CHECK(format(**l[8].result) == "5");
    CHECK_FALSE(p.update("x=4", [] { return true; }));
    CHECK(l.size() == 9);
}
TEST_CASE("pasted spaces around assignments and comments") {
    Scratchpad pad;
    REQUIRE(pad.update("\u00a0\u2009# sample\n\u202fwidth\u00a0=\u20091⁄2 ft\nwidth to in"));
    CHECK_FALSE(pad.lines()[0].result);
    CHECK(pad.lines()[1].name == "width");
    REQUIRE(pad.lines()[2].result);
    REQUIRE(*pad.lines()[2].result);
    CHECK(format(**pad.lines()[2].result) == "6\"");
}
TEST_CASE("incremental matches full evaluation") {
    std::mt19937 rng(21);
    std::vector<std::string> rows(25, "x=x+2");
    Scratchpad p;
    std::string inputs[] = {"x=12", "x=?", "x+2", "y=x/3", "y=x+y", "x=x+1", "x=1/3", "#", ""};
    for (int i = 0; i < 150; ++i) {
        rows[rng() % rows.size()] = inputs[rng() % 9];
        std::string text;
        for (auto& r : rows)
            text += r + "\n";
        Scratchpad fresh;
        fresh.update(text);
        p.update(text);
        for (size_t j = 0; j < fresh.lines().size(); ++j) {
            auto& a = p.lines()[j].result;
            auto& b = fresh.lines()[j].result;
            REQUIRE(bool(a) == bool(b));
            if (a) {
                REQUIRE(bool(*a) == bool(*b));
                if (*a)
                    CHECK(**a == **b);
                else
                    CHECK(a->error().message == b->error().message);
            }
        }
    }
}

TEST_CASE("cancelled edits leave a complete snapshot and allow later reuse") {
    Scratchpad pad;
    pad.update("width = 8 ft\nwidth * 2\nwidth * 3");
    int polls = 0;
    CHECK_FALSE(pad.update("width = 9 ft\nwidth * 2\nwidth * 3", [&] { return ++polls == 3; }));
    REQUIRE(pad.lines().size() == 3);
    CHECK(pad.lines().front().source == "width = 8 ft");
    CHECK(format(pad.lines().back().result.value().value()) == "24 ft");
    REQUIRE(pad.update("width = 9 ft\nwidth * 2\nwidth * 3"));
    CHECK(format(pad.lines().back().result.value().value()) == "27 ft");
}

TEST_CASE("variables cannot shadow units, constants or functions") {
    Scratchpad pad;
    pad.update("ft = 3\npi = 4\nsqrt = 5\nwrong name = 6\n2 ft to in\nsqrt(16)");
    REQUIRE(pad.lines().size() == 6);
    for (size_t i = 0; i < 4; ++i) {
        REQUIRE(pad.lines()[i].result);
        CHECK_FALSE(pad.lines()[i].result->has_value());
    }
    CHECK(format(pad.lines()[4].result.value().value()) == "24\"");
    CHECK(format(pad.lines()[5].result.value().value()) == "4");
}

TEST_CASE("cancelled edits and cache overflow preserve the last published values") {
    Scratchpad pad;
    REQUIRE(pad.update("x = 1\nx + 5"));
    std::string terms;
    for (int i = 0; i < 160; ++i)
        terms += "+1";
    for (int i = 0; i < 200; ++i) {
        int polls = 0;
        auto edit = "x = " + std::to_string(i) + terms + "\nx + 5";
        REQUIRE_FALSE(pad.update(edit, [&] { return ++polls == 2; }));
        REQUIRE(format(pad.lines().back().result.value().value()) == "6");
    }
    std::string suffix;
    for (int i = 0; i < 200; ++i)
        suffix += "\nx+" + std::to_string(i) + terms;
    REQUIRE(pad.update("x = 1" + suffix));
    REQUIRE(pad.update("x = 2" + suffix));
    CHECK(format(pad.lines().back().result.value().value()) == "361");
}
