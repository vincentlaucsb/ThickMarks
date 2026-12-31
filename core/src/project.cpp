#include <algorithm>
#include <fstream>
#include <glaze/glaze.hpp>
#include <miniz.h>
#include <random>
#include <set>
#include <stdexcept>
#include <thickmarks/engine.hpp>
#include <thickmarks/project.hpp>
namespace thickmarks {
namespace archive_detail {
using namespace std;
void require(bool, const char*);
struct BindingFile {
    int version;
    string sketch, sheet;
    vector<InkBinding> bindings;
};
string sketchKey(const View& v) {
    require(v.columns.size() == 1 && v.columns.contains("sketch"), "Missing sketch identity");
    auto& key = v.columns.at("sketch");
    require(key.size() == 32 && key.find_first_not_of("0123456789abcdef") == string::npos,
            "Invalid sketch identity");
    return key;
}
void validateSketch(const Sketch& drawing, const string& id, const set<string>& sheets) {
    require(drawing.scene.size() <= 8 * 1024 * 1024 && !glz::validate_json(drawing.scene),
            "Invalid or oversized sketch scene");
    require(drawing.bindings.size() <= 1024, "Too many sketch links");
    set<string> ids;
    for (auto& b : drawing.bindings) {
        require(sheets.contains(b.sheet) && b.sketch == id && !b.id.empty() && b.id.size() <= 64 &&
                    ids.insert(b.id).second && !b.cell.empty() && b.cell.size() <= 128 &&
                    !b.label.empty() && b.label.size() <= 640 && abs(b.dx) <= 1000000 &&
                    abs(b.dy) <= 1000000 && !b.strokes.empty() && b.strokes.size() <= 256,
                "Invalid or mismatched sketch link");
        checkText(b.label);
        set<string> strokes;
        for (auto& s : b.strokes)
            require(!s.empty() && s.size() <= 128 && strokes.insert(s).second &&
                        s.find_first_not_of(
                            "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-") ==
                            string::npos,
                    "Invalid stroke identity");
    }
}
void validateInspection(const Inspection& v) {
    require((v.axis == "width" || v.axis == "depth") && v.fraction > 0 && v.fraction < 1 &&
                v.zoom >= 0.1 && v.zoom <= 20 && !v.title.empty() && v.title.size() <= 128 &&
                v.fields.contains(v.focus) && v.fields.size() <= 128 && !v.parts.empty() &&
                v.parts.size() <= 128,
            "Invalid inspection settings");
    auto key = [](const string& name) {
        require(!name.empty() && name.size() <= 128 &&
                    name.find_first_not_of(
                        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") ==
                        string::npos,
                "Invalid model identifier");
    };
    for (auto& [name, f] : v.fields)
        key(name);
    for (auto& [name, p] : v.parts)
        key(name);
}
struct Manifest {
    string format;
    int version = 0;
    string id, name;
    Display defaults;
    vector<DocumentInfo> documents;
};
void require(bool ok, const char* why) {
    if (!ok)
        throw runtime_error(why);
}
void check(const Manifest& m) {
    require(m.format == "ThickMarks", "Expected a ThickMarks manifest");
    require(m.version == 1,
            "Unsupported project version. Open with a compatible ThickMarks release.");
    set<string> ids, names;
    auto unique = [&](const string& id) {
        require(id.size() >= 4 && id.size() <= 64 &&
                    id.find_first_not_of("0123456789abcdef") == string::npos &&
                    ids.insert(id).second,
                "Invalid or duplicate project/document ID");
    };
    unique(m.id);
    checkText(m.name);
    auto& f = m.defaults;
    require(f.divisions >= 2 && f.divisions <= 64 && !(f.divisions & (f.divisions - 1)) &&
                f.rounding >= 0 && f.rounding <= 2,
            "Invalid project display settings");
    require(!m.documents.empty() && m.documents.size() <= 1024, "Expected 1–1024 documents");
    for (auto& d : m.documents) {
        unique(d.id);
        checkText(d.name);
        require(d.name.find_first_of("\r\n#") == string::npos && !d.name.empty() &&
                    names.insert(d.name).second,
                "Empty or duplicate document name");
        require(d.type == "scratchpad" || d.type == "spreadsheet" || d.type == "sketch",
                "Unsupported document type");
    }
}
template <class T> string json(const T& obj) {
    auto result = glz::write_json(obj);
    require(bool(result), "Cannot encode project metadata");
    return std::move(*result);
}
struct Strict : glz::opts {
    bool validate_trailing_whitespace = true;
};
template <class T> T decode(const string& bytes) {
    T value{};
    constexpr auto options = [] {
        Strict o;
        o.error_on_missing_keys = true;
        return o;
    }();
    if (auto error = glz::read<options>(value, bytes))
        throw runtime_error("Invalid or unsupported project metadata. " +
                            glz::format_error(error, bytes));
    return value;
}
struct Writer {
    mz_zip_archive z{};
    size_t total = 0;
    Writer() {
        require(mz_zip_writer_init_heap(&z, 0, 0), "Cannot create ZIP");
    }
    ~Writer() {
        mz_zip_writer_end(&z);
    }
    void put(const string& path, const string& bytes) {
        checkText(bytes);
        total += bytes.size();
        require(total <= maxProjectBytes, "Project exceeds 128 MiB uncompressed");
        require(mz_zip_writer_add_mem(&z, path.c_str(), bytes.data(), bytes.size(),
                                      MZ_DEFAULT_COMPRESSION),
                "Cannot compress project entry");
    }
    string finish() {
        void* bytes = nullptr;
        size_t n = 0;
        require(mz_zip_writer_finalize_heap_archive(&z, &bytes, &n), "Cannot finish ZIP");
        unique_ptr<void, decltype(&mz_free)> guard(bytes, mz_free);
        require(n <= maxProjectBytes, "Archive exceeds 128 MiB");
        return {static_cast<const char*>(bytes), n};
    }
};
struct Reader {
    mz_zip_archive z{};
    map<string, pair<unsigned, size_t>> index;
    ~Reader() {
        if (z.m_pState)
            mz_zip_reader_end(&z);
    }
    void open(string_view bytes) {
        require(bytes.size() <= maxProjectBytes &&
                    mz_zip_reader_init_mem(&z, bytes.data(), bytes.size(), 0),
                "Corrupt or oversized project ZIP");
        size_t total = 0;
        require(z.m_total_files <= 2050, "Too many project entries");
        for (unsigned i = 0; i < z.m_total_files; ++i) {
            mz_zip_archive_file_stat stat{};
            require(mz_zip_reader_file_stat(&z, i, &stat) && stat.m_is_supported &&
                        !stat.m_is_encrypted && !stat.m_is_directory,
                    "Unsupported ZIP entry");
            string path = stat.m_filename;
            require(mz_zip_reader_get_filename(&z, i, nullptr, 0) == path.size() + 1 &&
                        path.find("..") == string::npos && !path.starts_with('/') &&
                        path.find_first_of(":\\") == string::npos,
                    "Invalid ZIP path");
            require(stat.m_uncomp_size <= maxProjectBytes - total,
                    "Expanded project exceeds 128 MiB");
            total += stat.m_uncomp_size;
            require(index.emplace(path, pair{i, size_t(stat.m_uncomp_size)}).second,
                    "Duplicate ZIP entry");
        }
    }
    string take(const string& path) {
        auto item = index.extract(path);
        if (!item)
            throw runtime_error("Missing project entry " + path);
        auto [i, n] = item.mapped();
        string data(n, '\0');
        require(mz_zip_reader_extract_to_mem(&z, i, data.data(), n, 0), "Damaged ZIP entry or CRC");
        checkText(data);
        return data;
    }
};
} // namespace archive_detail
using namespace archive_detail;
bool CounterField::wraps(std::string_view formula) {
    if (!formula.starts_with('='))
        return false;
    auto begin = formula.find_first_not_of(" \t", 1);
    auto end = formula.find_first_of("( \t", begin);
    if (end == formula.npos || end - begin != 7)
        return false;
    auto name = function(formula.substr(begin, end - begin));
    auto open = formula.find_first_not_of(" \t", end);
    return name && name->name == "counter" && open != formula.npos && formula[open] == '(';
}
std::optional<CounterField> CounterField::read(const std::string& raw) {
    if (!raw.starts_with(R"({"counter":)"))
        return {};
    constexpr auto options = [] {
        Strict o;
        o.error_on_missing_keys = true;
        return o;
    }();
    CounterField field;
    if (glz::read<options>(field, raw) || field.current < 0 || !wraps(field.counter) ||
        field.counter.contains('\0'))
        return {};
    return field;
}
std::string CounterField::encode() const {
    return json(*this);
}
void checkText(std::string_view s) {
    if (s.empty())
        return;
    require(s.find('\0') == s.npos && glz::validate_utf8(s.data(), s.size()),
            "Expected UTF-8 text without NUL bytes");
}
std::string newId() {
    std::random_device rng;
    std::string id;
    for (int i = 0; i < 4; ++i) {
        unsigned x = rng();
        for (int j = 0; j < 8; ++j, x >>= 4)
            id += "0123456789abcdef"[x & 15];
    }
    return id;
}
Document& Project::add(std::string title, bool sheet, std::string source, Dialect dialect) {
    require(documents.size() < 1024 && tabs.size() < 4096, "Too many project items");
    require(title.find_first_of("\r\n#") == std::string::npos && !title.empty() &&
                std::ranges::none_of(documents, [&](auto& d) { return d.info.name == title; }),
            "Choose a unique item name");
    Document d{{newId(), sheet ? "spreadsheet" : "scratchpad", std::move(title)}};
    if (sheet) {
        d.sheet = std::make_unique<Sheet>(source, dialect);
        d.meta.dialect = d.sheet->dialect();
    } else
        d.text = std::move(source);
    tabs.push_back({d.info.id});
    return documents.emplace_back(std::move(d));
}
Document& Project::addSketch(std::string title) {
    auto& d = add(std::move(title));
    d.info.type = "sketch";
    d.sketch.emplace();
    return d;
}
namespace {
std::vector<Project::Tab> singleTabs(const Project& p) {
    std::vector<Project::Tab> result;
    for (auto& d : p.documents)
        result.push_back({d.info.id});
    return result;
}
void checkTabs(const Project& p, const std::vector<Project::Tab>& tabs) {
    std::map<std::string, std::string> items;
    for (auto& d : p.documents)
        items.emplace(d.info.id, d.info.type);
    require(tabs.size() <= 4096, "Too many tabs");
    std::set<std::string> visible;
    for (auto& tab : tabs) {
        require(!tab.empty(), "Empty tab");
        std::set<std::string> kinds;
        for (auto& id : tab) {
            auto node = items.find(id);
            require(node != items.end(), "Unknown tab item");
            require(kinds.insert(node->second).second, "A tab can contain one item of each kind");
            visible.insert(id);
        }
    }
    require(visible.size() == items.size(), "Each item needs at least one tab");
}
} // namespace
size_t Project::setMember(const std::string& item, size_t at, bool show) {
    auto next = tabs;
    if (show && at == next.size())
        next.emplace_back();
    auto& group = next.at(at);
    if (show)
        group.push_back(item);
    else {
        require(std::erase(group, item) == 1, "Item is not in this tab");
        if (group.empty())
            next.erase(next.begin() + at);
    }
    checkTabs(*this, next);
    tabs = std::move(next);
    return std::min(at, tabs.size() - 1);
}
size_t Project::moveItem(const std::string& item, size_t to, std::optional<size_t> source) {
    auto next = tabs;
    require(to <= next.size(), "Unknown tab");
    if (to == next.size())
        next.emplace_back();
    auto from =
        std::ranges::find_if(next, [&](auto& t) { return std::ranges::find(t, item) != t.end(); });
    if (source) {
        require(*source < tabs.size(), "Unknown source tab");
        from = next.begin() + *source;
    }
    require(from != next.end() && std::ranges::find(*from, item) != from->end(), "Unknown item");
    if (&*from == &next[to])
        return to;
    std::erase(*from, item);
    next[to].push_back(item);
    if (from->empty()) {
        if (from < next.begin() + to)
            --to;
        next.erase(from);
    }
    checkTabs(*this, next);
    tabs = std::move(next);
    return to;
}
void Project::moveTab(size_t from, size_t to) {
    require(to < tabs.size(), "Unknown tab");
    auto group = std::move(tabs.at(from));
    tabs.erase(tabs.begin() + from);
    tabs.insert(tabs.begin() + to, std::move(group));
}
void Project::reorder(size_t from, size_t to) {
    bool simple = tabs == singleTabs(*this);
    auto d = std::move(documents.at(from));
    documents.erase(documents.begin() + from);
    documents.insert(documents.begin() + std::min(to, documents.size()), std::move(d));
    if (simple)
        tabs = singleTabs(*this);
}
std::string Project::archive() const {
    Manifest m{"ThickMarks", 1, id, name, defaults};
    for (auto& d : documents)
        m.documents.push_back(d.info);
    check(m);
    Writer zip;
    zip.put("manifest.json", json(m));
    if (inspection) {
        validateInspection(*inspection);
        zip.put("inspection.json", json(*inspection));
    }
    checkTabs(*this, tabs);
    if (tabs != singleTabs(*this))
        zip.put("tabs.json", json(tabs));
    set<string> sheets;
    for (auto& d : documents)
        if (d.sheet)
            sheets.insert(d.info.id);
    for (auto& d : documents) {
        auto& key = d.info.id;
        require(bool(d.sheet) == (d.info.type == "spreadsheet"),
                "Document content does not match its type");
        require(bool(d.sketch) == (d.info.type == "sketch"), "Missing or unexpected sketch");
        if (d.sketch) {
            validateSketch(*d.sketch, key, sheets);
            zip.put("sketches/" + key + ".json", d.sketch->scene);
            zip.put("bindings/" + key + ".json", json(BindingFile{2, key, {}, d.sketch->bindings}));
        } else if (d.info.type == "scratchpad")
            zip.put("scratchpads/" + key + ".txt", d.text);
        else {
            d.validate();
            zip.put("spreadsheets/" + key + ".csv", d.sheet->csv());
            zip.put("metadata/" + key + ".json", json(d.meta));
        }
    }
    return zip.finish();
}
Project Project::read(std::string_view bytes) {
    Project p;
    if (!bytes.starts_with("PK\x03\x04") && !bytes.starts_with("PK\x05\x06")) {
        checkText(bytes);
        p.add("Scratchpad", false, std::string(bytes));
        return p;
    }
    Reader zip;
    zip.open(bytes);
    auto m = decode<Manifest>(zip.take("manifest.json"));
    check(m);
    p.id = m.id;
    p.name = m.name;
    p.defaults = m.defaults;
    set<string> sheets, names;
    for (auto& d : m.documents) {
        names.insert(d.name);
        if (d.type == "spreadsheet")
            sheets.insert(d.id);
    }
    auto readDrawing = [&](Document& d, const string& owner) {
        auto& key = d.info.id;
        auto file = decode<BindingFile>(zip.take("bindings/" + key + ".json"));
        require(file.version == (owner.empty() ? 2 : 1) && file.sketch == key &&
                    file.sheet == owner,
                "Unsupported or mismatched sketch links");
        auto& drawing = d.sketch.emplace();
        drawing.scene = zip.take("sketches/" + key + ".json");
        drawing.bindings = std::move(file.bindings);
        if (owner.empty())
            validateSketch(drawing, key, sheets);
        else
            validateSketch(drawing, key, {owner});
    };
    vector<pair<size_t, Document>> legacy;
    for (auto& info : m.documents) {
        Document d{info};
        auto& key = info.id;
        if (info.type == "scratchpad")
            d.text = zip.take("scratchpads/" + key + ".txt");
        else if (info.type == "sketch")
            readDrawing(d, {});
        else {
            auto source = zip.take("spreadsheets/" + key + ".csv");
            d.meta = decode<Metadata>(zip.take("metadata/" + key + ".json"));
            // Original Windows prototype stored sketches as named sheet views.
            for (auto& v : d.meta.views)
                if (v.type == "sketch") {
                    auto base = v.name;
                    std::replace_if(
                        base.begin(), base.end(),
                        [](char c) { return c == '#' || c == '\r' || c == '\n'; }, '_');
                    if (base.empty())
                        base = "Sketch";
                    auto title = base;
                    for (int n = 2; !names.insert(title).second; ++n)
                        title = base + " " + std::to_string(n);
                    Document sketch{{sketchKey(v), "sketch", title}};
                    readDrawing(sketch, key);
                    require(m.documents.size() + legacy.size() < 1024, "Too many project items");
                    legacy.emplace_back(p.documents.size(), std::move(sketch));
                }
            std::erase_if(d.meta.views, [](auto& v) { return v.type == "sketch"; });
            d.sheet = std::make_unique<Sheet>(source, d.meta.dialect);
            d.validate();
        }
        p.documents.push_back(std::move(d));
    }
    p.tabs = singleTabs(p);
    if (zip.index.contains("inspection.json")) {
        p.inspection = decode<Inspection>(zip.take("inspection.json"));
        validateInspection(*p.inspection);
    }
    if (zip.index.contains("tabs.json")) {
        require(legacy.empty(), "Mixed legacy and current tab formats");
        p.tabs = decode<vector<Project::Tab>>(zip.take("tabs.json"));
    }
    for (auto& [owner, d] : legacy) {
        m.documents.push_back(d.info);
        if (p.tabs[owner].size() == 1)
            p.tabs[owner].push_back(d.info.id);
        else
            p.tabs.push_back({d.info.id});
        p.documents.push_back(std::move(d));
    }
    if (!legacy.empty())
        check(m);
    checkTabs(p, p.tabs);
    require(zip.index.empty(), "Unknown ZIP entries. Use a compatible version to preserve them.");
    return p;
}
void saveProject(const Project& p, const std::filesystem::path& target) {
    namespace fs = std::filesystem;
    auto path = fs::absolute(target);
    if (fs::exists(path)) {
        std::ifstream in(path, std::ios::binary);
        char sig[4]{};
        in.read(sig, 4);
        require(std::string_view(sig, 4) == "PK\x03\x04",
                "Save As a new project to preserve the original file");
    }
    auto data = p.archive();
    auto dir = path.parent_path() / ("." + newId() + ".tmp");
    require(fs::create_directory(dir), "Cannot reserve temporary directory");
    auto tmp = dir / "data";
    try {
        std::ofstream out(tmp, std::ios::binary);
        out.write(data.data(), data.size());
        out.close();
        require(bool(out), "Cannot write temporary project file");
        fs::rename(tmp, path);
        std::error_code ec;
        fs::remove(dir, ec);
    } catch (...) {
        std::error_code ec;
        fs::remove(tmp, ec);
        fs::remove(dir, ec);
        throw;
    }
}
} // namespace thickmarks
