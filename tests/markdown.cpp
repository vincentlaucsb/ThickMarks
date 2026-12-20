#include <catch2/catch_test_macros.hpp>
#include <thickmarks/markdown.hpp>
using namespace thickmarks;
TEST_CASE("ordinary Markdown tables, escaped comments, display and rounded values") {
    Scratchpad pad;
    pad.update("# Drawer *plan*\nwidth=1 in / 3 # a|b `ok`\n\n## Cost\n$2*4");
    auto md = markdown(pad.lines(), {16, Rounding::Nearest, 1, "mm"});
    CHECK(md.find("# Drawer \\*plan\\*") != md.npos);
    CHECK(md.find("a\\|b") != md.npos);
    CHECK(md.find("1/3\"") != md.npos);
    CHECK(md.find("Display:") != md.npos);
    CHECK(md.find("Nearest 1/16\": 5/16\"") != md.npos);
    CHECK(md.find("## Cost") != md.npos);
    CHECK(md.find("$8") != md.npos);
}

TEST_CASE("export labels signed rounding and keeps errors local") {
    Scratchpad pad;
    pad.update("# A & B\n-1/3\"\n1/0\n## Estimate\nsqrt(2)");
    auto down = markdown(pad.lines(), {16, Rounding::Down});
    CHECK(down.find("# A &amp; B") != down.npos);
    CHECK(down.find("Down 1/16\": -3/8\"") != down.npos);
    CHECK(down.find("Error: Division by zero") != down.npos);
    CHECK(down.find("≈ 1.414") != down.npos);
    auto up = markdown(pad.lines(), {16, Rounding::Up});
    CHECK(up.find("Up 1/16\": -5/16\"") != up.npos);
    auto exact = markdown(pad.lines(), {16, Rounding::Nearest, -1, {}, false});
    CHECK(exact.find("Nearest") == exact.npos);
    CHECK(exact.find("-1/3\"") != exact.npos);
}
