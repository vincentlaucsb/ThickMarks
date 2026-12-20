#include <catch2/catch_test_macros.hpp>
#include <thickmarks/number.hpp>
using namespace thickmarks;
TEST_CASE("exact literals") {
    auto x = Number::literal("0.1") + Number::literal("0.2");
    REQUIRE(x.exact());
    CHECK(x.str() == "0.3");
    CHECK(Number(144).root().str() == "12");
    CHECK_FALSE(Number(2).root().exact());
}

TEST_CASE("decimal previews preserve the exact source value") {
    auto third = Number(1) / Number(3);
    CHECK(third.str(true) == "0.33333333333333…");
    CHECK((third * Number(3)).str() == "1");
    CHECK(Number::literal("000.025E+02").str() == "2.5");
    CHECK(Number::literal("1e-100").power(-1).str() == "1" + std::string(100, '0'));
    CHECK_THROWS_AS(Number::literal("1e1025"), std::domain_error);
    CHECK_THROWS_AS(Number::literal(std::string(1025, '1')), std::domain_error);
}
TEST_CASE("inexact arithmetic obeys explicit rounding direction") {
    const auto n = Number(2).root() * Number(-1);
    CHECK(n.rounded(Rounding::Down).compare(-2) == 0);
    CHECK(n.rounded(Rounding::Up).compare(-1) == 0);
    CHECK(n.rounded(Rounding::Nearest).compare(-1) == 0);
    CHECK_FALSE((n / Number(2)).exact());
    CHECK_THROWS_AS(Number(-1).root(), std::domain_error);
}
