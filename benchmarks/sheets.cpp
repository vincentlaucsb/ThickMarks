#include <algorithm>
#include <chrono>
#include <iostream>
#include <numeric>
#include <random>
#include <thickmarks/views.hpp>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <psapi.h>
#endif
using namespace thickmarks;
using namespace std::chrono;
template <class F> void measure(const char* name, int n, F fn) {
    auto start = steady_clock::now();
    for (int i = 0; i < n; ++i)
        fn(i);
    std::cout << name << " (" << n << ") "
              << duration<double, std::milli>(steady_clock::now() - start).count() / n << " ms\n";
}
size_t resident() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS info{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &info, sizeof(info)))
        return info.WorkingSetSize;
#endif
    return 0;
}
int main() {
    for (int rows : {100, 10000, 100000}) {
        std::string raw;
        for (int i = 1; i <= rows; ++i) {
            raw += "Part " + std::to_string(i) + ",22 in,0017,3,";
            if (i % 100 == 1)
                raw += "=B" + std::to_string(i) + "*D" + std::to_string(i);
            raw += "\n";
        }
        std::cout << rows << " rows\n";
        Book b;
        std::string id, encoded;
        measure("load", 3, [&](int) {
            Project p;
            id = p.add("Parts", true, raw).info.id;
            b = Book(std::move(p));
        });
        measure("CSV save", 3, [&](int) { encoded = b.doc(id).sheet->csv(); });
        if (raw != encoded)
            throw std::runtime_error("CSV mismatch");
        measure("edit dependent", 1, [&](int) { b.apply({{{id, {0, 3}}, "4"}}); });
        std::mt19937 rng(42);
        measure("random edit", 1000,
                [&](int i) { b.apply({{{id, {int(rng() % rows), 3}}, std::to_string(i)}}); });
        if (rows != 100000)
            continue;
        std::vector<Edit> edits;
        for (int i = 0; i < 10000; ++i)
            edits.push_back({{id, {i, 2}}, "0042"});
        measure("paste 10k", 1, [&](int) { b.apply(edits); });
        b.project.add("Stock", true, raw);
        b.project.add("Design", false, "42 in");
        measure("project save", 3, [&](int) { encoded = b.project.archive(); });
        std::cout << "archive bytes " << encoded.size() << '\n';
        auto& formats = b.doc(id).meta.formats;
        auto base = resident();
        for (int step : {100, 1}) {
            for (int i = 0; i < rows; i += step)
                formats[label({i, 1})] = {"mm", 16, 0};
            std::cout << "formats " << formats.size() << " working set delta (bytes) "
                      << int64_t(resident()) - int64_t(base) << '\n';
        }
    }
    Project p;
    std::string raw = "1\n";
    for (int i = 1; i < 10000; ++i)
        raw += "=A" + std::to_string(i) + "+1\n";
    auto id = p.add("Chain", true, raw).info.id;
    Book chain(std::move(p));
    measure("10k chain", 3, [&](int i) { chain.apply({{{id, {0, 0}}, std::to_string(i + 2)}}); });
    Project workshop;
    std::string parts = "Part,Length,Quantity,Completed\n";
    for (int i = 0; i < 1000; ++i)
        parts += "Side " + std::to_string(i) + ",22 in,1000,0\n";
    auto& sheet = workshop.add("Cuts", true, parts);
    mapView(sheet, "Bench", "cutlist",
            {{"label", 0}, {"length", 1}, {"quantity", 2}, {"completed", 3}}, true);
    Book cuts(std::move(workshop));
    auto& d = cuts.project.documents[0];
    Projection view(cuts, d, d.meta.views.front());
    auto visible = view.order;
    std::erase_if(visible, [&](auto& row) { return !view.text(row, "label").contains("2"); });
    std::ranges::sort(visible, {}, [&](auto& row) { return view.text(row, "label"); });
    measure("increment sorted filtered", 100,
            [&](int) { cuts.apply({view.count(visible[10], "plus")}); });
}
