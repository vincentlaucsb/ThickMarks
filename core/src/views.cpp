#include <algorithm>
#include <thickmarks/views.hpp>
namespace thickmarks {
void identifyRows(Document& d) {
    if (d.meta.views.empty())
        return;
    for (int r = 0; r < d.sheet->rows(); ++r) {
        auto key = label({r, 0});
        if (!d.meta.rowIds.contains(key))
            d.meta.rowIds[key] = newId();
    }
}
void mapView(Document& d, std::string name, std::string type, Mapping map, bool header, bool add) {
    auto prior = std::ranges::find(d.meta.views, name, &View::name);
    if (name.empty() || (type != "cutlist" && type != "checklist"))
        throw std::invalid_argument("Choose a view name and type");
    View v{name, type, {}, header};
    if (!map.contains("label") || (type == "cutlist" && !map.contains("length")))
        throw std::invalid_argument("Map a label and a length for cuts");
    if (add && !map.contains("completed")) {
        int c = d.sheet->cols();
        if (header)
            d.sheet->set({0, c}, "Completed");
        else
            d.sheet->structure(false, c, false);
        map["completed"] = c;
    }
    if (!map.contains("completed"))
        throw std::invalid_argument("Map Completed or explicitly add a column");
    std::set<int> used;
    for (auto& [role, c] : map) {
        if (c < 0 || c >= d.sheet->cols() || !used.insert(c).second)
            throw std::invalid_argument("Choose different existing columns for each role");
        auto key = label({0, c});
        auto& id = d.meta.columnIds[key];
        if (id.empty())
            id = newId();
        v.columns[role] = id;
    }
    auto& views = d.meta.views;
    auto it = std::ranges::find(views, name, &View::name);
    if (it == views.end())
        views.push_back(std::move(v));
    else {
        v.order = it->order;
        *it = std::move(v);
    }
    identifyRows(d);
}
Projection::Projection(const Book& b, const Document& d, const View& v)
    : book(b), document(d), view(v) {
    for (auto& [role, id] : v.columns) {
        for (auto& [key, found] : d.meta.columnIds)
            if (id == found)
                columns[role] = address(key)->pos.col;
        if (!columns.contains(role) || columns.at(role) >= d.sheet->cols())
            throw std::invalid_argument("Missing column for " + role + ". Remap this view.");
    }
    if (!columns.contains("label") || !columns.contains("completed") ||
        (v.type == "cutlist" && !columns.contains("length")))
        throw std::invalid_argument("Incomplete view mapping");
    for (int r = v.header ? 1 : 0; r < d.sheet->rows(); ++r) {
        auto it = d.meta.rowIds.find(label({r, 0}));
        if (it != d.meta.rowIds.end())
            rows[it->second] = r;
    }
    std::set<std::string> used;
    for (auto& id : v.order)
        if (rows.contains(id) && used.insert(id).second)
            order.push_back(id);
    for (int r = v.header ? 1 : 0; r < d.sheet->rows(); ++r) {
        auto it = d.meta.rowIds.find(label({r, 0}));
        if (it != d.meta.rowIds.end() && used.insert(it->second).second)
            order.push_back(it->second);
    }
}
Cell Projection::target(const std::string& row, const std::string& role) const {
    return {document.info.id, {rows.at(row), columns.at(role)}};
}
std::string Projection::text(const std::string& row, const std::string& role) const {
    return columns.contains(role) ? book.display(target(row, role)) : "";
}
Edit Projection::edit(const std::string& row, const std::string& role, std::string value) const {
    auto key = target(row, role);
    if (book.source(key).starts_with('='))
        throw std::invalid_argument("Calculated cell. Edit the formula in the grid.");
    return {key, std::move(value)};
}
namespace {
int integer(const Value& v, int fallback, bool boolean = false) {
    if (v.type == Value::Empty)
        return fallback;
    if (v.type == Value::Boolean && boolean)
        return v.number.value.compare(0) != 0;
    auto n = v.number.value.exact();
    if (v.type != Value::Numeric || v.number.dim != Dimension{} || !n || denominator(*n) != 1 ||
        *n < 0 || *n > 2147483647)
        throw std::invalid_argument("Use nonnegative whole counts");
    return n->convert_to<int>();
}
} // namespace
Progress Projection::progress(const std::string& row) const {
    Progress p;
    try {
        auto done = target(row, "completed");
        const auto value = book.value(done);
        p.computed = !value.total && book.source(done).starts_with('=');
        if (columns.contains("quantity"))
            p.required = integer(book.value(target(row, "quantity")), 1);
        if (value.total) {
            if (columns.contains("quantity") && p.required != *value.total)
                throw std::invalid_argument(
                    "Counter goal differs from Quantity. Check the formula.");
            p.required = *value.total;
        }
        p.done = integer(value, 0, view.type == "checklist" && p.required == 1);
        if (view.type == "cutlist") {
            for (std::string role : {"length", "width", "thickness"})
                if (columns.contains(role)) {
                    auto v = book.value(target(row, role));
                    if (v.type != Value::Numeric || v.number.dim != Dimension{1} ||
                        v.number.value.compare(0) <= 0)
                        throw std::invalid_argument("Check " + role + " at " + document.info.name +
                                                    "." + label(target(row, role).pos) +
                                                    ". Enter a positive length with units.");
                    auto& n = v.number.value;
                    auto normalized =
                        n.exact() ? n.exact()->str() : n.decimal().str(50, std::ios::scientific);
                    if (role == "length")
                        p.fence = normalized;
                    p.dimensions += role + "=" + normalized + ";";
                    if (!p.description.empty())
                        p.description += " × ";
                    p.description += format(v.number, "in");
                }
            auto it = document.meta.history.find(row + "/" + view.columns.at("completed"));
            auto old = it == document.meta.history.end() || it->second.empty() ? nullptr
                                                                               : &it->second.back();
            if (p.done) {
                if (!old || old->count != p.done)
                    p.warning = "No verified dimensions for " + std::to_string(p.done) +
                                " recorded pieces. Check them against " + p.description + ".";
                else if (old->dimensions != p.dimensions)
                    p.warning = std::to_string(p.done) + " recorded at " + old->description +
                                ". Now required: " + p.description + ".";
            }
        }
        if (p.done > p.required)
            p.warning += " Recorded count exceeds the new quantity.";
    } catch (const std::exception& e) {
        p.error = e.what();
    }
    return p;
}
Edit Projection::count(const std::string& row, const std::string& action) const {
    auto p = progress(row);
    if (p.computed)
        throw std::invalid_argument("Completed is calculated. Edit the formula in the grid.");
    if (!p.error.empty())
        throw std::invalid_argument(p.error);
    int count = p.done;
    if (action == "reset")
        count = 0;
    else if (action == "retain") {
        if (count > p.required)
            throw std::invalid_argument("Reduce the recorded count or revise quantity first");
    } else if (action == "minus" && count > 0) {
        if (!p.warning.empty() && (view.type == "cutlist" || count <= p.required))
            throw std::invalid_argument("Review the dimensions before adjusting progress");
        --count;
    } else if (!p.warning.empty())
        throw std::invalid_argument("Review recorded work first");
    else if (action == "all")
        count = p.required;
    else if (action == "plus" && count < p.required)
        ++count;
    else
        throw std::invalid_argument("Count outside the required quantity");
    auto key = target(row, "completed");
    auto change = book.value(key).total ? Edit{key, CounterField{book.source(key), count}.encode()}
                                        : edit(row, "completed", std::to_string(count));
    if (view.type == "checklist" && p.required == 1 &&
        book.value(change.cell).type == Value::Boolean)
        change.source = count ? "TRUE" : "FALSE";
    if (view.type == "cutlist") {
        change.log = row + "/" + view.columns.at("completed");
        change.record = Cut{count, p.dimensions, p.description, action};
    }
    return change;
}
} // namespace thickmarks
