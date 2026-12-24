#include <charconv>
#include <csv.hpp>
#include <set>
#include <sstream>
#include <thickmarks/engine.hpp>
#include <thickmarks/project.hpp>
namespace thickmarks {
std::string column(int i) {
    std::string result;
    for (; i >= 0; i = i / 26 - 1)
        result.insert(result.begin(), char('A' + i % 26));
    return result;
}
std::string label(Pos p) {
    return column(p.col) + std::to_string(p.row + 1);
}
std::string Address::str() const {
    return (fixedCol ? "$" : "") + column(pos.col) + (fixedRow ? "$" : "") +
           std::to_string(pos.row + 1);
}
std::optional<Address> address(std::string_view s) {
    Address a;
    if ((a.fixedCol = s.starts_with('$')))
        s.remove_prefix(1);
    int n = 0;
    while (!s.empty() && s.front() >= 'A' && s.front() <= 'Z') {
        n = 26 * n + s.front() - 'A' + 1;
        if (n > 16384)
            return {};
        s.remove_prefix(1);
    }
    if (!n)
        return {};
    if ((a.fixedRow = s.starts_with('$')))
        s.remove_prefix(1);
    int r = 0;
    if (s.empty() || s[0] == '0')
        return {};
    auto [end, err] = std::from_chars(s.data(), s.data() + s.size(), r);
    if (err != std::errc{} || end != s.data() + s.size() || r < 1 || r > 1048576)
        return {};
    a.pos = {r - 1, n - 1};
    return a;
}
namespace {
void bounds(int rows, int cols) {
    if (rows < 0 || cols < 0 || rows > 1048576 || cols > 16384 || int64_t(rows) * cols > 10000000)
        throw std::length_error(
            "Sheet exceeds 1,048,576 rows, 16,384 columns or 10 million fields");
}
template <char D, char Q>
std::string writeRows(int rows, const std::function<int(int)>& cols, const Sheet::Renderer& render,
                      const Dialect& style) {
    std::ostringstream out;
    csv::DelimWriter<std::ostringstream, D, Q> writer(out);
    writer.set_auto_flush(false);
    std::vector<std::string> fields;
    std::string result = style.bom ? "\xef\xbb\xbf" : "";
    for (int r = 0; r < rows; ++r) {
        fields.resize(cols(r));
        for (int c = 0; c < int(fields.size()); ++c)
            fields[c] = render({r, c});
        writer.write_row(fields);
        if (style.newline != "\n") {
            writer.flush();
            auto line = out.view();
            result.append(line.substr(0, line.size() - 1)).append(style.newline);
            out.str({});
        }
    }
    writer.flush();
    result += out.view();
    if (rows && !style.terminated)
        result.resize(result.size() - style.newline.size());
    return result;
}
} // namespace
std::string Sheet::serialize(int rows, const std::function<int(int)>& cols,
                             const Renderer& renderer, Dialect style) {
    auto write = [&]<char D>() {
        if (style.quote == "'")
            return writeRows<D, '\''>(rows, cols, renderer, style);
        return writeRows<D, '"'>(rows, cols, renderer, style);
    };
    if (style.separator == "\t")
        return write.template operator()<'\t'>();
    if (style.separator == ";")
        return write.template operator()<';'>();
    if (style.separator == "|")
        return write.template operator()<'|'>();
    return write.template operator()<','>();
}
struct Sheet::Storage {
    csv::DataFrame<> frame;
    unsigned serial = 0;
};
Sheet::~Sheet() = default;
Sheet::Sheet(std::string_view input, Dialect dialect)
    : data(std::make_unique<Storage>()), style(std::move(dialect)) {
    checkText(input);
    if (style.separator.size() != 1 ||
        std::string(",;\t|").find(style.separator) == std::string::npos ||
        (style.quote != "\"" && style.quote != "'"))
        throw std::invalid_argument("Unsupported CSV dialect");
    style.bom = input.starts_with("\xef\xbb\xbf");
    if (style.bom)
        input.remove_prefix(3);
    style.terminated = input.ends_with('\n');
    style.newline = input.find("\r\n") != input.npos ? "\r\n" : "\n";
    if (input.empty())
        return;
    csv::CSVFormat format;
    format.delimiter(style.separator[0])
        .quote(style.quote[0])
        .no_header()
        .variable_columns(csv::VariableColumnPolicy::KEEP);
    auto reader = csv::parse(input, format);
    // The positional DataFrame still requires named, equal-width columns.
    // Hold parser rows only during import and materialize each field once.
    std::vector<csv::CSVRow> parsed;
    int width = 0;
    for (auto& row : reader) {
        width = std::max(width, std::max(1, int(row.size())));
        bounds(int(parsed.size()) + 1, width);
        parsed.push_back(std::move(row));
    }
    while (cols() < width)
        structure(false, cols(), false);
    std::vector<std::string> values(width);
    for (auto& row : parsed) {
        int c = 0;
        for (auto field : row)
            values[c++] = field.get<std::string>();
        widths.push_back(std::max(c, 1));
        while (c < width)
            values[c++].clear();
        data->frame.insert_row(data->frame.n_rows(), values);
    }
}
int Sheet::rows() const {
    return int(widths.size());
}
int Sheet::cols() const {
    return int(data->frame.n_cols());
}
std::string Sheet::raw(Pos p) const {
    if (p.row < 0 || p.col < 0 || p.row >= rows() || p.col >= widths[p.row])
        return {};
    return std::as_const(data->frame)[size_t(p.row)][size_t(p.col)].get<std::string>();
}
Sheet::Extent Sheet::extent(int r) const {
    return {rows(), cols(), r >= 0 && r < rows() ? widths[r] : 0};
}
void Sheet::trim(int row, Extent previous) {
    while (rows() > previous.rows)
        structure(true, rows() - 1, true);
    if (!previous.cols && !rows()) {
        data = std::make_unique<Storage>();
        return;
    }
    while (cols() > previous.cols)
        structure(false, cols() - 1, true);
    if (row >= 0 && row < rows())
        widths[row] = std::min(widths[row], previous.width);
}
void Sheet::set(Pos p, const std::string& value) {
    if (p.row < 0 || p.col < 0 || p.row >= 1048576 || p.col >= 16384)
        throw std::out_of_range("Invalid cell position");
    checkText(value);
    bounds(std::max(rows(), p.row + 1), std::max(cols(), p.col + 1));
    while (cols() <= p.col)
        structure(false, cols(), false);
    while (rows() <= p.row)
        structure(true, rows(), false);
    data->frame[size_t(p.row)][size_t(p.col)] = std::string_view(value);
    widths[p.row] = std::max(widths[p.row], p.col + 1);
}
void Sheet::structure(bool row, int i, bool remove) {
    int n = row ? rows() : cols();
    if (i < 0 || i > n || (remove && i == n))
        throw std::out_of_range("Outside data");
    if (!remove)
        bounds(rows() + row, cols() + !row);
    auto& frame = data->frame;
    if (row) {
        if (remove) {
            frame[size_t(i)].erase();
            widths.erase(widths.begin() + i);
        } else {
            if (!cols())
                structure(false, 0, false);
            frame.insert_row(i, std::vector<std::string>(cols()));
            widths.insert(widths.begin() + i, cols());
        }
    } else {
        if (remove) {
            if (cols() == 1)
                throw std::invalid_argument("Keep at least one column");
            frame.column_view(size_t(i)).erase();
        } else
            frame.insert_column(i, "field" + std::to_string(++data->serial));
        for (auto& w : widths)
            if (i < w)
                w = std::max(1, w + (remove ? -1 : 1));
    }
}
std::string Sheet::csv(Renderer render) const {
    if (!render)
        render = [this](Pos p) { return raw(p); };
    return serialize(rows(), [this](int r) { return widths[r]; }, render, style);
}
std::optional<Pos> Document::lookup(std::string_view name) const {
    if (auto a = address(name))
        return a->pos;
    for (auto& [key, value] : meta.aliases)
        if (value == name)
            return address(key).value().pos;
    return {};
}
namespace {
bool validName(const std::string& name) {
    auto tokens = tokenize(name);
    return !address(name) && tokens && tokens->size() == 2 && tokens->front().kind == Token::Name &&
           tokens->front().text == name && name.find_first_of(".$'#") == name.npos && !unit(name) &&
           name != "pi" && name != "e" && name != "to" && name != "TRUE" && name != "FALSE";
}
} // namespace
void Document::alias(Pos pos, const std::string& name) {
    auto key = label(pos);
    if (name.empty()) {
        meta.aliases.erase(key);
        return;
    }
    if (!validName(name) || lookup(name).value_or(pos) != pos)
        throw std::invalid_argument(
            "Choose a unique identifier other than an address, unit or constant");
    if (!meta.identities.contains(key))
        meta.identities[key] = newId();
    meta.aliases[key] = name;
}
void Document::validate() const {
    auto valid = [](const std::string& key) {
        auto a = address(key);
        return a && label(a->pos) == key;
    };
    std::set<std::string> ids, names;
    for (auto axis : {&meta.rowIds, &meta.columnIds})
        for (auto& [key, id] : *axis)
            if (!valid(key) || id.empty() || !ids.insert(id).second)
                throw std::invalid_argument("Invalid mapped identity");
    std::set<std::string> viewNames;
    for (auto& v : meta.views)
        if (v.name.empty() || !viewNames.insert(v.name).second ||
            (v.type != "cutlist" && v.type != "checklist"))
            throw std::invalid_argument("Invalid or duplicate view");
    for (auto& [key, id] : meta.identities)
        if (!valid(key) || id.empty() || !ids.insert(id).second)
            throw std::invalid_argument("Invalid cell ID");
    for (auto& [key, name] : meta.aliases)
        if (!valid(key) || !validName(name) || !names.insert(name).second ||
            !meta.identities.contains(key))
            throw std::invalid_argument("Invalid or duplicate cell alias");
    for (auto& [key, f] : meta.formats)
        if (!valid(key) || f.divisions < 2 || f.divisions > 64 ||
            (f.divisions & (f.divisions - 1)) || f.rounding < 0 || f.rounding > 2)
            throw std::invalid_argument("Invalid cell display settings");
}
} // namespace thickmarks
