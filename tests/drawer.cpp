#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <thickmarks/views.hpp>
using namespace thickmarks;
namespace {
Project fixture(std::string name = "WorkbenchPullout") {
    std::ifstream f(EXAMPLES_DIR "/" + name + ".thickmarks", std::ios::binary);
    REQUIRE(f.good());
    return Project::read(std::string(std::istreambuf_iterator<char>(f), {}));
}
struct Drawer : Book {
    Drawer(Project p = fixture()) : Book(std::move(p)) {}
    Document& sizes() {
        return project.documents.at(1);
    }
    Document& parts() {
        return project.documents.at(2);
    }
    Cell field(std::string name) {
        return {sizes().info.id, sizes().lookup(name).value()};
    }
    auto set(std::string name, std::string source) {
        return apply({input(field(name), source)});
    }
    void expect(Cell c, Rational inches) {
        INFO(label(c.pos) << " " << display(c));
        REQUIRE(value(c).type == Value::Numeric);
        CHECK(value(c).number.in("in").compare(inches) == 0);
    }
    void cuts(Rational between, Rational width, Rational depth = 19,
              Rational stock = Rational(3, 4)) {
        Projection v(*this, parts(), parts().meta.views.at(0));
        REQUIRE(v.order.size() == 3);
        for (int i = 0; i < 3; ++i) {
            auto row = v.order[i];
            auto p = v.progress(row);
            INFO(p.error);
            CHECK(p.error.empty());
            CHECK(p.warning.empty());
            CHECK(p.required == (i == 2 ? 1 : 2));
            expect(v.target(row, "length"), i == 0 ? Rational(20) : i == 1 ? between : width);
            expect(v.target(row, "width"), i == 2 ? depth : Rational(3));
            expect(v.target(row, "thickness"), i == 2 ? Rational(1, 2) : stock);
        }
    }
};
} // namespace
TEST_CASE("Workbench pullout measurements, cuts, undo and reload") {
    Drawer b;
    b.expect(b.field("OutsideWidth"), {171, 8});
    b.expect(b.field("ClearDepth"), {37, 2});
    b.cuts({159, 8}, {163, 8});
    SECTION("two grooves") {
        b.set("FrontRecess", "0 in");
        b.set("BackRecess", "0 in");
        b.cuts({159, 8}, {163, 8}, {37, 2});
    }
    SECTION("clearance") {
        b.set("WidthClearance", "1/16 in");
        b.cuts({159, 8}, {325, 16});
    }
    SECTION("asymmetric") {
        b.set("LeftRecess", "1/8 in");
        b.cuts({159, 8}, {81, 4});
    }
    SECTION("corrections") {
        auto undo = b.set("Opening", "23 in");
        b.cuts({41, 2}, 21);
        auto stock = b.set("Stock", "18 mm");
        // 22 inches less 36 mm. Add 12.7 mm for the bottom.
        b.cuts({2614, 127}, {5355, 254}, {4847, 254}, {90, 127});
        auto redo = b.apply(stock);
        b.apply(undo);
        b.cuts({159, 8}, {163, 8});
        b.set("Opening", "23 in");
        b.apply(redo);
        Drawer again(Project::read(b.project.archive()));
        again.cuts({2614, 127}, {5355, 254}, {4847, 254}, {90, 127});
    }
}
TEST_CASE("Wrong sign changes completed work without an automatic design verdict") {
    Drawer b;
    Projection v(b, b.parts(), b.parts().meta.views.at(0));
    auto row = v.order.back();
    b.apply({v.count(row, "plus")});
    auto undo = b.set("PanelWidth", "=ClearWidth - LeftRecess - RightRecess");
    b.expect(v.target(row, "length"), {155, 8});
    CHECK(v.progress(row).error.empty());
    CHECK_FALSE(v.progress(row).warning.empty());
    b.apply(undo);
    CHECK(v.progress(row).warning.empty());
    b.set("PanelWidth", "=0 in");
    CHECK(v.progress(row).error.contains("Parts.C4"));
    for (auto formula : {"=1 in / 0", "=PanelDepth + 1 kg", "=PanelWidth", "=#REF!"}) {
        b.set("PanelWidth", formula);
        CHECK(b.value(b.field("PanelWidth")).type == Value::Fault);
        CHECK(b.source(b.field("PanelWidth")) == formula);
    }
}
TEST_CASE("Distributable box plans retain model identities and exact saw sizes") {
    for (auto key : {"WorkbenchPullout", "ButtBox", "PocketBox", "DeepRecess", "QuarterJoint"}) {
        INFO(key);
        Drawer b(fixture(key));
        auto& view = b.project.inspection.value();
        REQUIRE(view.parts.size() == 5);
        REQUIRE(view.fields.at("PanelWidth").cell == b.sizes().meta.identities.at("B24"));
        CHECK(view.parts.at("Bottom").row == b.parts().meta.rowIds.at("A4"));
        for (auto& d : b.project.documents) {
            if (!d.sheet)
                continue;
            for (int r = 0; r < d.sheet->rows(); ++r)
                for (int c = 0; c < d.sheet->cols(); ++c)
                    CHECK(b.value({d.info.id, {r, c}}).type != Value::Fault);
            for (auto& mapping : d.meta.views) {
                Projection v(b, d, mapping);
                for (auto& row : v.order) {
                    auto progress = v.progress(row);
                    CHECK(progress.error.empty());
                    CHECK(progress.warning.empty());
                }
            }
        }
        std::string name = key;
        if (name == "QuarterJoint") {
            b.expect({b.parts().info.id, {2, 2}}, {167, 8});
            b.expect({b.parts().info.id, {3, 2}}, {167, 8});
            b.expect({b.parts().info.id, {3, 3}}, {39, 2});
            b.expect({b.parts().info.id, {3, 4}}, {1, 4});
        } else if (name == "DeepRecess")
            b.cuts({155, 8}, {163, 8}, 19, 1);
        else if (name == "WorkbenchPullout")
            b.cuts({159, 8}, {163, 8});
        else
            b.cuts({159, 8}, {163, 8}, {37, 2});
        auto again = Project::read(b.project.archive());
        CHECK(again.inspection->fields.at("PanelWidth").cell == view.fields.at("PanelWidth").cell);
        CHECK(again.inspection->parts.at("Left").row == view.parts.at("Left").row);
    }
}
