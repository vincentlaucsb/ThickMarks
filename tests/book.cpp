#include <catch2/catch_test_macros.hpp>
#include <thickmarks/book.hpp>
using namespace thickmarks;
TEST_CASE("Exact scratch regressions and cross-sheet invalidation") {
    for (auto s : {"49 3/8\" / 3", "(36 3/4\" - 2 * 23/32\") / 3", "120 V * 8 A * 40 hours",
                   "18 mm to in", "5' 7 3/8\" to cm"})
        REQUIRE(evaluate(s));
    CHECK(format(*evaluate("49 3/8\" / 3")) == "16 11/24\"");
    Project p;
    auto a = p.add("Parameters", true, "24 in,=A1/2,=10+2").info.id;
    auto b = p.add("Drawer Parts", true, "=Parameters.Width - 2 in,=A1*2").info.id;
    Book book(std::move(p));
    Cell width{a, {0, 0}}, part{b, {0, 0}}, other{b, {0, 1}};
    book.alias(width, "Width");
    CHECK(book.display(part) == "22\"");
    auto count = book.evaluations;
    book.apply({{width, "23 in"}});
    CHECK(book.evaluations - count == 3);
    CHECK(book.display(other) == "42\"");
    book.apply({{width, "='Drawer Parts'.B1"}});
    CHECK(book.display(part) == "#CYCLE!");
    CHECK(book.value(part).error.message.contains("Width"));
    book.apply({{width, "25 in"}});
    CHECK(book.display(part) == "23\"");
    book.alias(width, "Depth");
    book.rename(a, "Stock size");
    CHECK(book.doc(b).sheet->raw({0, 0}) == "='Stock size'.Depth - 2 in");
    book.structure(a, true, 0, false);
    CHECK(book.doc(a).lookup("Depth") == Pos{1, 0});
    book.move({a, {1, 0}}, {2, 0});
    CHECK(book.display(part) == "23\"");
    book.structure(a, true, 2, true);
    CHECK(book.display(part) == "#REF!");
    CHECK(Book::copied("=$A1+A$1+$A$1+SUM(B1:C2)", {1, 1}) == "=$A2+B$1+$A$1+SUM(C2:D3)");
    book.apply({{part, "=1/0"}});
    CHECK(book.display(part) == "#DIV/0!");
    book.apply({{part, "=2+"}});
    CHECK(book.display(part) == "#PARSE!");
    book.apply({{part, "=Missing"}});
    CHECK(book.display(part) == "#NAME?");
    book.apply({{part, "=42 > 3"}});
    CHECK(book.display(part) == "TRUE");
    book.apply({{part, "=IF(TRUE,4,FALSE)"}});
    CHECK(book.display(part) == "4");
    book.apply({{part, "=COUNTIF(A1:A2;3)"}});
    CHECK(book.display(part) == "#UNSUPPORTED!");
    book.apply({{part, "=2 in+3 kg"}});
    CHECK(book.display(part) == "#UNIT!");
    book.doc(b).info.formulas = false;
    book.rebuild();
    CHECK(book.display(part) == "=2 in+3 kg");
}
TEST_CASE("Undo restores a ragged CSV shape after a paste") {
    Project p;
    auto id = p.add("Stock", true, "a,b\nc").info.id;
    Book b(std::move(p));
    auto undo = b.apply({{{id, {1, 2}}, "12"}, {{id, {4, 4}}, "9"}});
    auto redo = b.apply(undo);
    CHECK(b.doc(id).sheet->csv() == "a,b\nc");
    b.apply(redo);
    CHECK(b.display({id, {4, 4}}) == "9");
}
TEST_CASE("Long forward chains are iterative") {
    Project p;
    std::string data;
    for (int i = 2; i <= 3000; ++i)
        data += "=A" + std::to_string(i) + "+1\n";
    auto id = p.add("Chain", true, data + "1").info.id;
    Book b(std::move(p));
    CHECK(b.display({id, {0, 0}}) == "3000");
}
TEST_CASE("Workshop functions, lazy branches and comparisons") {
    for (auto [s, expected] : std::vector<std::pair<std::string, std::string>>{
             {"hypot(3 ft, 4 ft)", "5 ft"},
             {"cath(5 ft,3 ft)", "4 ft"},
             {"hypot(2;3;6)", "7"},
             {"cath(7;2;3)", "6"},
             {"ROUND_TO(49 3/8 in / 3, 1/16 in)", "16 7/16\""},
             {"IF(0==0,0,10/0)", "0"},
             {"1 > 2 ? 1/0 : 3", "3"},
             {"IFERROR(1/0,2)", "2"},
             {"SUM(1 ft,12 in,304.8 mm)", "3 ft"},
             {"STDDEV(1;2;3)", "1"},
             {"median(1,3,2,4)", "2.5"},
             {"mod(-5;2)", "-1"},
             {"cbrt(8)", "2"},
             {"AND(1<=2,2>=1,2!=1,1<2,NOT(FALSE))", "1"},
             {"pow(3,2)", "9"}}) {
        CAPTURE(s);
        auto q = evaluate(s);
        REQUIRE(q);
        CHECK(format(*q) == expected);
    }
    CHECK(abs(evaluate("sin(30)")->value.decimal() - Decimal("0.5")) < Decimal("1e-40"));
    CHECK(evaluate("atan2(1;0)")->preferred == "deg");
    for (auto s : {"ROUND_TO(1,0)", "ROUND_TO(1 ft,1 kg)", "sqrt(-1)", "sin(1 ft)", "cath(3;4)",
                   "log(0)", "asin(2)"})
        CHECK_FALSE(evaluate(s));
}
TEST_CASE("Range aggregation handles blanks and edits") {
    Project p;
    auto id = p.add("Sheet", true,
                    "1 ft,=SUM(A1:A4)\n12 "
                    "in,=AVERAGE(A1:A4)\nText,=COUNTA(A1:A4)\n,=COUNT(A1:A4)\n0,=IF(A5==0;0;10/A5)")
                  .info.id;
    Book b(std::move(p));
    CHECK(b.display({id, {0, 1}}) == "2 ft");
    CHECK(b.display({id, {1, 1}}) == "1 ft");
    CHECK(b.display({id, {2, 1}}) == "3");
    CHECK(b.display({id, {3, 1}}) == "2");
    CHECK(b.display({id, {4, 1}}) == "0");
    b.structure(id, true, 1, false);
    CHECK(b.doc(id).sheet->raw({0, 1}) == "=SUM(A1:A5)");
    b.apply({{{id, {1, 0}}, "3 kg"}});
    CHECK(b.display({id, {0, 1}}) == "#UNIT!");
    b.structure(id, true, 1, true);
    CHECK(b.display({id, {0, 1}}) == "2 ft");
}
