#include <catch2/catch_test_macros.hpp>
#include <thickmarks/book.hpp>
using namespace thickmarks;
TEST_CASE("Counters expose progress separately from the changing goal") {
    Project p;
    auto id = p.add("Stock", true, "3").info.id;
    Book b(std::move(p));
    Cell qty{id, {0, 0}}, cuts{id, {0, 1}}, done{id, {0, 2}}, goal{id, {0, 3}}, left{id, {0, 4}};
    b.apply({b.input(cuts, "=COUNTER(A1*2)"),
             {done, "=B1+10"},
             {goal, "=counter_total(B1)"},
             {left, "=SUM(COUNTER_REMAINING(B1),1)"}});
    CHECK(b.display(cuts) == "0");
    CHECK(b.display(goal) == "6");
    CHECK(b.display(left) == "7");
    b.apply({b.step(cuts, Book::Step::Add)});
    auto undo = b.apply({b.step(cuts, Book::Step::Add)});
    CHECK(b.display(done) == "12");
    CHECK(b.display(left) == "5");
    CHECK(b.value(cuts).total == 6);
    CHECK(b.source(cuts) == "=COUNTER(A1*2)");
    auto redo = b.apply(undo);
    CHECK(b.display(cuts) == "1");
    b.apply(redo);
    CHECK(b.display(cuts) == "2");
    b.apply({{qty, "0"}});
    CHECK(b.display(cuts) == "2");
    CHECK(b.display(goal) == "0");
    CHECK(b.display(left) == "1");
    CHECK(b.apply({b.step(cuts, Book::Step::Add)}).empty());
    b.apply({b.input(cuts, "=counter(6)")});
    CHECK(b.display(cuts) == "2");
    b.apply({b.step(cuts, Book::Step::Reset)});
    CHECK(b.display(cuts) == "0");
    CHECK(b.display(goal) == "6");
    CHECK(b.apply({b.step(cuts, Book::Step::Subtract)}).empty());
    for (auto invalid : {"=COUNTER(-1)", "=COUNTER(1.5)", "=COUNTER(12 in)", "=COUNTER(2147483648)",
                         "=COUNTER_TOTAL(A1)", "=COUNTER(3)+1"}) {
        b.apply({b.input(cuts, invalid)});
        CHECK(b.value(cuts).type == Value::Fault);
        CHECK_THROWS(b.step(cuts, Book::Step::Add));
    }
}
TEST_CASE("Counter CSV uses one escaped field and preserves edits and references") {
    Project project;
    auto id = project.add("Cuts", true, "6").info.id;
    Book b(std::move(project));
    Cell key{id, {0, 1}}, total{id, {0, 2}};
    b.apply({b.input(key, "=COUNTER(MAX(A1, 2))"), {total, "=COUNTER_TOTAL(B1)"}});
    b.apply({b.step(key, Book::Step::Add)});
    auto csv = b.doc(id).sheet->csv();
    Sheet fields(csv);
    CHECK(fields.cols() == 3);
    CHECK(fields.raw({0, 1}) == R"json({"counter":"=COUNTER(MAX(A1, 2))","current":1})json");
    auto copied = Book::copied(fields.raw({0, 1}), {1, 0});
    REQUIRE(CounterField::read(copied));
    CHECK(CounterField::read(copied)->counter == "=COUNTER(MAX(A2, 2))");
    Book restored(Project::read(b.project.archive()));
    CHECK(restored.display(key) == "1");
    CHECK(restored.display(total) == "6");
    restored.structure(id, true, 0, false);
    CHECK(restored.source({id, {1, 1}}) == "=COUNTER(MAX(A2, 2))");
    CHECK(restored.display({id, {1, 1}}) == "1");
    CHECK(restored.display({id, {1, 2}}) == "6");
    Project external;
    auto& sheet = external.add("Imported", true, csv);
    sheet.info.formulas = false;
    Cell imported{sheet.info.id, {0, 1}};
    Book trusted(std::move(external));
    CHECK(trusted.value(imported).type == Value::Text);
    CHECK(trusted.doc(imported.sheet).sheet->csv() == csv);
    trusted.doc(imported.sheet).info.formulas = true;
    trusted.rebuild();
    CHECK(trusted.display(imported) == "1");
    CHECK(trusted.value(imported).total == 6);
    CHECK_FALSE(CounterField::read(R"json({"counter":"=COUNTER(6)","current":-2})json"));
    CHECK_FALSE(CounterField::read(R"json({"counter":"=COUNTER(6)"})json"));
}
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
