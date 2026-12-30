#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thickmarks/scratchpad.hpp>
#include <thickmarks/views.hpp>

using namespace thickmarks;
namespace {
void require(bool ok, const std::string& why) {
    if (!ok)
        throw std::runtime_error(why);
}

void verify(Book& book, bool box, int width) {
    auto& project = book.project;
    require(project.name == (box ? "Cigar box" : "Drawer cabinet") &&
                project.documents.size() == 4 && project.tabs.size() == 4,
            "Unexpected project or tabs");
    auto& parts = project.documents.at(2);
    auto& tasks = project.documents.at(3);
    require(parts.info.name == "Parts" && tasks.info.name == "Assembly" && parts.sheet &&
                tasks.sheet,
            "Expected parts and assembly sheets");
    for (auto& d : project.documents) {
        require(d.info.formulas, "Disabled formulas");
        if (d.sheet)
            for (int r = 0; r < d.sheet->rows(); ++r)
                for (int c = 0; c < d.sheet->cols(); ++c) {
                    Cell key{d.info.id, {r, c}};
                    require(book.value(key).type != Value::Fault,
                            d.info.name + "." + label(key.pos) + " " + book.display(key));
                }
    }
    Projection cuts(book, parts, parts.meta.views.at(0)),
        checklist(book, tasks, tasks.meta.views.at(0));
    const std::vector<int> counts =
        box ? std::vector{2, 2, 1, 1, 2, 2} : std::vector{2, 2, 6, 6, 3};
    require(cuts.view.type == "cutlist" && cuts.order.size() == counts.size(), "Missing cuts");
    for (size_t i = 0; i < counts.size(); ++i) {
        auto p = cuts.progress(cuts.order.at(i));
        require(p.error.empty() && p.warning.empty() && p.done == 0 && p.required == counts[i],
                "Incorrect cut " + std::to_string(i) + " " + p.error);
    }
    require(checklist.view.type == "checklist" && checklist.order.size() == 2 &&
                checklist.progress(checklist.order.at(box ? 0 : 1)).required == (box ? 4 : 3),
            "Incorrect checklist");
    if (box)
        require(checklist.text(checklist.order.front(), "notes") ==
                    "Check ¼\" stock, then dry fit.\nKeep the lid flush.",
                "CSV content changed");

    auto length = [&](int row, int col, double inches) {
        Cell key{parts.info.id, {row, col}};
        auto value = book.value(key);
        require(value.type == Value::Numeric &&
                    value.number.in("in").compare(Rational(int(inches * 16), 16)) == 0,
                label(key.pos) + " unexpected " + book.display(key));
    };
    if (box) {
        length(4, 2, width - 0.625);
        length(4, 3, 6.375);
        length(1, 3, 2.75);
    } else {
        length(4, 2, width - 3.5);
        length(3, 3, 8.75);
        length(5, 2, width - 2.5);
        length(5, 3, 16);
    }
    auto& text = project.documents.front().text;
    Scratchpad pad;
    pad.update(text, {}, book.variables(text));
    require(!pad.lines().empty(), "Missing scratchpad lines");
    auto& result = pad.lines().back().result;
    require(result && *result &&
                (**result).in("in").compare(Rational(8 * width - (box ? 5 : 20), 8)) == 0,
            "Unexpected scratchpad result");
}
} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 4, "Usage: thickmarks_authoring file cigar-box|drawer-cabinet width");
        const bool box = std::string_view(argv[2]) == "cigar-box";
        require(box || std::string_view(argv[2]) == "drawer-cabinet", "Unknown fixture");
        int width = std::stoi(argv[3]);
        std::ifstream input(argv[1], std::ios::binary);
        require(input.good(), "Missing project");
        Book book(Project::read(std::string(std::istreambuf_iterator<char>(input), {})));
        verify(book, box, width);
        auto& params = book.project.documents.at(1);
        require(params.sheet && params.lookup("Width") == Pos{1, 1}, "Missing Width alias");
        require(book.value({params.info.id, {1, 1}}).number.in("in").compare(width) == 0,
                "Incorrect parameter");
        book.apply({{{params.info.id, {1, 1}}, std::to_string(width + 2) + " in"}});
        verify(book, box, width + 2);
        Book again(Project::read(book.project.archive()));
        verify(again, box, width + 2);
        require(book.project.tabs == again.project.tabs, "Layout changed");
        for (size_t i = 0; i < 4; ++i) {
            auto& a = book.project.documents[i];
            auto& b = again.project.documents[i];
            require(a.meta.views.size() == b.meta.views.size(), "View count changed");
            for (size_t j = 0; j < a.meta.views.size(); ++j) {
                auto& x = a.meta.views[j];
                auto& y = b.meta.views[j];
                require(x.name == y.name && x.type == y.type && x.columns == y.columns &&
                            x.header == y.header && x.order == y.order,
                        "View changed");
            }
            require(a.info.id == b.info.id && a.info.name == b.info.name && a.text == b.text &&
                        a.meta.aliases == b.meta.aliases &&
                        a.meta.identities == b.meta.identities && a.meta.rowIds == b.meta.rowIds &&
                        a.meta.columnIds == b.meta.columnIds &&
                        (!a.sheet || (b.sheet && a.sheet->csv() == b.sheet->csv())),
                    "Document changed");
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
