#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <thickmarks/project.hpp>
using namespace thickmarks;
TEST_CASE("Projects preserve ordered IDs and protect legacy text") {
    Project p;
    p.name = "工房";
    p.defaults.divisions = 32;
    auto id = p.add("Ideas", false, "3′").info.id;
    p.add("Parts", true, "a,b\n1,2").alias({1, 0}, "CountParts");
    CHECK_THROWS(p.documents.back().alias({1, 1}, "A2"));
    CHECK_THROWS(p.documents.back().alias({1, 1}, "CountParts"));
    p.reorder(1, 0);
    auto zip = p.archive();
    auto q = Project::read(zip);
    CHECK(q.name == p.name);
    CHECK(q.id == p.id);
    CHECK(q.documents[1].info.id == id);
    CHECK(q.documents[1].text == "3′");
    CHECK(q.defaults.divisions == 32);
    CHECK(q.documents[0].meta.aliases.at("A2") == "CountParts");
    CHECK(Project::read("22 in").documents.front().text == "22 in");
    CHECK_THROWS(Project::read(zip.substr(0, zip.size() / 2)));
    CHECK_THROWS(Project::read(std::string("PK\0", 3)));
    auto path = std::filesystem::temp_directory_path() / (newId() + ".thickmarks");
    std::ofstream(path) << "legacy";
    CHECK_THROWS(saveProject(p, path));
    CHECK(std::filesystem::file_size(path) == 6);
    std::filesystem::remove(path);
    saveProject(p, path);
    saveProject(p, path);
    auto size = std::filesystem::file_size(path);
    p.documents[1].info.id = p.documents[0].info.id;
    CHECK_THROWS(saveProject(p, path));
    CHECK(std::filesystem::file_size(path) == size);
    std::filesystem::remove(path);
}
#include <catch2/matchers/catch_matchers.hpp>
#include <miniz.h>
TEST_CASE("Unsupported versions and repeated entries fail closed") {
    for (bool duplicate : {false, true}) {
        mz_zip_archive zip{};
        REQUIRE(mz_zip_writer_init_heap(&zip, 0, 0));
        std::string manifest =
            R"({"format":"ThickMarks","version":2,"id":"0123","name":"Test","defaults":{"unit":"","divisions":16,"rounding":0},"documents":[]})";
        for (int i = 0; i <= int(duplicate); ++i)
            REQUIRE(
                mz_zip_writer_add_mem(&zip, "manifest.json", manifest.data(), manifest.size(), 6));
        void* buffer = nullptr;
        size_t n = 0;
        REQUIRE(mz_zip_writer_finalize_heap_archive(&zip, &buffer, &n));
        std::string bytes(static_cast<char*>(buffer), n);
        mz_free(buffer);
        mz_zip_writer_end(&zip);
        CHECK_THROWS_WITH(
            Project::read(bytes),
            duplicate ? "Duplicate ZIP entry"
                      : "Unsupported project version. Open with a compatible ThickMarks release.");
    }
}

TEST_CASE("Positional CSV preserves headerless ragged text and edits after reader destruction") {
    const std::string bytes =
        "001;1e3;2026-04-01;123456789123456789123456789;\r\n\"22\"\"\";\"line\n二;three\";=4/0\r\n";
    Sheet s(bytes, {";"});
    REQUIRE(s.rows() == 2);
    CHECK(s.cols() == 5);
    CHECK(s.raw({1, 1}) == "line\n二;three");
    CHECK(s.csv() == bytes);
    s.set({0, 1}, "007");
    s.structure(true, 1, false);
    s.structure(false, 1, false);
    CHECK(s.raw({0, 2}) == "007");
    s.structure(true, 1, true);
    s.structure(false, 1, true);
    CHECK(s.raw({1, 2}) == "=4/0");
    CHECK(Sheet(s.csv(), {";"}).raw({0, 1}) == "007");
    CHECK(Sheet("a\tb\n1\t2", {"\t"}).csv() == "a\tb\n1\t2");
    CHECK(address("$AB12")->str() == "$AB12");
    CHECK_FALSE(address("A0"));
}

#include <thickmarks/views.hpp>
TEST_CASE("Sketch document links use cell identities and separate archive entries without Qt") {
    Project p;
    p.addSketch("Layout");
    auto& d = p.add("Plans", true, "Width,14 in\nSide,=B1-2 in");
    CHECK_THROWS(mapView(d, "Layout", "sketch", {}, false, false));
    CHECK(d.meta.rowIds.empty());
    auto id = p.documents.front().info.id;
    auto& sketch = *p.documents.front().sketch;
    d.alias({1, 1}, "SideLength");
    auto cell = d.meta.identities.at("B2");
    sketch.bindings.push_back({newId(), id, d.info.id, cell, "Side", {"s1", "s2"}});
    sketch.bindings.push_back({newId(), id, d.info.id, cell, "Side", {"s3"}});
    auto bytes = p.archive();
    CHECK(bytes.find("sketches/" + id + ".json") != std::string::npos);
    CHECK(bytes.find("bindings/" + id + ".json") != std::string::npos);
    Book book(Project::read(bytes));
    auto& doc = book.project.documents.back();
    CHECK(book.doc(id).sketch->bindings.size() == 2);
    CHECK(book.doc(id).sketch->bindings.front().id == sketch.bindings.front().id);
    book.rename(doc.info.id, "Cabinet");
    book.structure(doc.info.id, true, 0, false);
    CHECK(doc.meta.identities.at("B3") == cell);
    book.move({doc.info.id, {2, 1}}, {2, 2});
    CHECK(doc.meta.identities.at("C3") == cell);
    book.structure(doc.info.id, false, 2, true);
    CHECK(doc.meta.identities.empty());
    auto restored = Project::read(book.project.archive());
    CHECK(restored.documents[0].sketch->bindings[0].cell == cell);
    CHECK(restored.tabs.size() == 2);
    sketch.bindings[0].sheet = newId();
    CHECK_THROWS(p.archive());
    sketch.bindings[0].sheet = d.info.id;
    sketch.scene = "{";
    CHECK_THROWS(p.archive());
    sketch.scene = "{}";
    p.documents.front().info.id = "../invalid";
    CHECK_THROWS(p.archive());
}

TEST_CASE("Tab groups keep content independent and reject invalid membership") {
    Project p;
    auto pad = p.add("Ideas", false, "42").info.id;
    auto sheet = p.add("Wood", true, "22").info.id;
    auto drawing = p.addSketch("Front").info.id;
    auto second = p.addSketch("Back").info.id;
    REQUIRE(p.tabs.size() == 4);
    CHECK(p.moveItem(pad, 1) == 0);
    CHECK(p.moveItem(drawing, 0) == 0);
    CHECK_THROWS(p.moveItem(second, 0));
    CHECK_THROWS(p.moveItem("unknown", 0));
    p.moveTab(0, 1);
    auto copy = Project::read(p.archive());
    CHECK(copy.tabs == p.tabs);
    CHECK(copy.documents[0].info.id == pad);
    REQUIRE(copy.tabs.at(1) == Project::Tab{sheet, pad, drawing});
    CHECK(copy.moveItem(sheet, copy.tabs.size()) == 2);
    CHECK(copy.tabs[1] == Project::Tab{pad, drawing});
    CHECK(copy.tabs.back() == Project::Tab{sheet});
    copy.tabs.push_back({pad, pad});
    CHECK_THROWS(copy.archive());
    copy.tabs.pop_back();
    copy.tabs.pop_back();
    CHECK_THROWS(copy.archive());
}

TEST_CASE("One sheet can appear in several saved tabs without copying data") {
    Project p;
    auto sheet = p.add("Parts", true, "2").info.id;
    auto pad = p.add("Notes").info.id;
    auto sketch = p.addSketch("Diagram").info.id;
    p.setMember(sheet, 1, true);
    p.setMember(sheet, 2, true);
    p.setMember(pad, 2, true);
    auto q = Project::read(p.archive());
    CHECK(q.tabs == p.tabs);
    CHECK(q.documents.size() == 3);
    CHECK_THROWS(q.setMember(sheet, 1, true));
    CHECK_THROWS(q.setMember(sketch, 2, false));
    CHECK_THROWS(q.setMember("0000", 0, true));
    q.setMember(sheet, 0, false);
    REQUIRE(q.tabs.size() == 2);
    CHECK(q.tabs[0] == Project::Tab{pad, sheet});
    q.moveItem(pad, q.tabs.size(), 1);
    CHECK(q.tabs[0] == Project::Tab{pad, sheet});
    CHECK(q.tabs[1] == Project::Tab{sketch, sheet});
    CHECK(q.tabs[2] == Project::Tab{pad});
}
