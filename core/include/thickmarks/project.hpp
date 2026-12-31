#pragma once
#include "sheet.hpp"
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>
namespace thickmarks {
std::string newId();
struct Display {
    std::string unit;
    int divisions = 16, rounding = 0;
};
struct DocumentInfo {
    std::string id, type, name;
    bool formulas = true;
};
struct View {
    std::string name, type;
    std::map<std::string, std::string> columns;
    bool header = true;
    std::vector<std::string> order;
};
struct Cut {
    int count = 0;
    std::string dimensions, description, action;
};
// A single field in the sheet's CSV. The formula stays editable, while the
// count is user input that must survive recalculation and structural edits.
struct CounterField {
    std::string counter;
    int current = 0;
    static bool wraps(std::string_view formula);
    static std::optional<CounterField> read(const std::string& raw);
    std::string encode() const;
};
struct Metadata {
    std::map<std::string, std::vector<Cut>> history;
    std::map<std::string, std::string> rowIds, columnIds;
    std::vector<View> views;
    Dialect dialect;
    std::map<std::string, std::string> identities;
    std::map<std::string, Display> formats;
    std::map<std::string, std::string> aliases;
};
struct InkBinding {
    std::string id, sketch, sheet, cell, label;
    std::vector<std::string> strokes;
    double dx = 10, dy = 0;
};
struct Sketch {
    std::string scene = R"({"elements":[],"order":[]})";
    std::vector<InkBinding> bindings;
};
struct Document {
    DocumentInfo info;
    std::string text;
    Metadata meta;
    std::unique_ptr<Sheet> sheet;
    std::optional<Sketch> sketch;
    void alias(Pos, const std::string&);
    std::optional<Pos> lookup(std::string_view) const;
    void validate() const;
};
struct ModelField {
    std::string sheet, cell;
    bool input = false;
};
struct ModelPart {
    std::string sheet, row, color;
};
struct Inspection {
    std::string title, axis, focus, model;
    double fraction = 0.5, zoom = 1;
    std::map<std::string, ModelField> fields;
    std::map<std::string, ModelPart> parts;
};
struct Project {
    std::optional<Inspection> inspection;
    std::string id = newId(), name = "Untitled";
    Display defaults;
    std::vector<Document> documents;
    using Tab = std::vector<std::string>;
    std::vector<Tab> tabs;
    Document& addSketch(std::string name);
    // Tabs hold references. Every item remains reachable in at least one tab.
    size_t moveItem(const std::string& id, size_t to, std::optional<size_t> from = {});
    size_t setMember(const std::string& id, size_t tab, bool show);
    void moveTab(size_t from, size_t to);
    Document& add(std::string name, bool spreadsheet = false, std::string source = {},
                  Dialect dialect = {});
    void reorder(size_t from, size_t to);
    std::string archive() const;
    static Project read(std::string_view bytes);
};
constexpr size_t maxProjectBytes = 128 * 1024 * 1024;
void checkText(std::string_view);
void saveProject(const Project&, const std::filesystem::path&);
} // namespace thickmarks
