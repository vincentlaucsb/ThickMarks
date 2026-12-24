#include <catch2/catch_test_macros.hpp>
#include <thickmarks/views.hpp>
using namespace thickmarks;
TEST_CASE("Mappings survive renamed headers, duplicate labels and structure") {
    Project p;
    auto& d = p.add("Stock", true, "Task,Length\nSide,22 in\nSide,12 in");
    auto id = d.info.id;
    mapView(d, "Shop", "cutlist", {{"label", 0}, {"length", 1}}, true, true);
    mapView(d, "Tasks", "checklist", {{"label", 0}, {"completed", 2}}, true);
    Book b(Project::read(p.archive()));
    auto& sheet = b.doc(id);
    Projection cuts(b, sheet, sheet.meta.views[0]), tasks(b, sheet, sheet.meta.views[1]);
    auto row = cuts.order[1];
    auto undo = b.apply({tasks.edit(row, "completed", "1")});
    CHECK(cuts.text(row, "completed") == "1");
    CHECK(cuts.text(cuts.order[0], "completed") == "");
    b.apply(undo);
    b.apply({{{id, {0, 1}}, "Stock length"}});
    b.structure(id, false, 1, false);
    Projection shifted(b, sheet, sheet.meta.views[0]);
    CHECK(shifted.text(row, "length") == "12 in");
    b.moveColumn(id, 2, 1);
    Projection moved(b, sheet, sheet.meta.views[0]);
    CHECK(moved.text(row, "length") == "12 in");
    b.structure(id, false, 1, true);
    CHECK_THROWS(Projection(b, sheet, sheet.meta.views[0]));
}
TEST_CASE("Four cuts remain attached to their old dimensions until reviewed") {
    Project p;
    auto params = p.add("Parameters", true, "24 in,3").info.id;
    auto& d = p.add("Parts", true,
                    "Part,Length,Quantity,Completed\nSide,=Parameters.A1-2 "
                    "in,=Parameters.B1*2,0\nSide,1 ft,2,1\nBase,304.8 mm,2,0\nTop,12.001 in,2,0");
    auto id = d.info.id;
    mapView(d, "Workshop", "cutlist",
            {{"label", 0}, {"length", 1}, {"quantity", 2}, {"completed", 3}}, true);
    Book b(std::move(p));
    auto& doc = b.doc(id);
    Projection cuts(b, doc, doc.meta.views[0]);
    auto row = cuts.order[0];
    CHECK(cuts.progress(cuts.order[1]).fence == cuts.progress(cuts.order[2]).fence);
    CHECK(cuts.progress(cuts.order[1]).fence != cuts.progress(cuts.order[3]).fence);
    CHECK_FALSE(cuts.progress(cuts.order[1]).warning.empty());
    for (int i = 0; i < 4; ++i) {
        auto undo = b.apply({cuts.count(row, "plus")});
        CHECK(undo.size() == 1);
    }
    auto undo = b.apply({{{params, {0, 0}}, "23 1/2 in"}});
    auto state = cuts.progress(row);
    CHECK(state.done == 4);
    CHECK(state.warning.contains("22\""));
    CHECK(state.warning.contains("21 1/2\""));
    CHECK_THROWS(cuts.count(row, "plus"));
    Book again(Project::read(b.project.archive()));
    auto& loaded = again.doc(id);
    CHECK(Projection(again, loaded, loaded.meta.views[0]).progress(row).warning == state.warning);
    auto reset = b.apply({cuts.count(row, "reset")});
    CHECK(cuts.progress(row).done == 0);
    b.apply(reset);
    CHECK(cuts.progress(row).warning == state.warning);
    auto keep = b.apply({cuts.count(row, "retain")});
    CHECK(cuts.progress(row).warning.empty());
    b.apply(keep);
    b.apply(undo);
    CHECK(cuts.progress(row).warning.empty());
    b.apply({{{params, {0, 1}}, "1"}});
    CHECK(cuts.progress(row).done == 4);
    CHECK_FALSE(cuts.progress(row).warning.empty());
}
