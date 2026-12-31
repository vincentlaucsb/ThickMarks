#include "grid.hpp"
#include "cad.hpp"
#ifdef THICKMARKS_SKETCH
#include "sketch.hpp"
#endif
#include <QClipboard>
#include <QGuiApplication>
#include <algorithm>
#include <numeric>
#include <thickmarks/views.hpp>
namespace thickmarks {
namespace {
QString qs(const std::string& s) {
    return QString::fromStdString(s);
}
} // namespace
QString Grid::checks() const {
    QStringList messages;
    for (auto& d : book.project.documents) {
        if (!d.sheet || !d.info.formulas || d.info.name != "Checks")
            continue;
        auto cell = [&](int row, int col) { return Cell{d.info.id, {row, col}}; };
        if (book.source(cell(0, 0)) != "Enabled" || book.source(cell(0, 1)) != "Name" ||
            book.source(cell(0, 2)) != "Condition" || book.source(cell(0, 3)) != "Message")
            continue;
        for (int r = 1; r < d.sheet->rows(); ++r) {
            auto enabled = book.value(cell(r, 0));
            if (enabled.type != Value::Boolean || !enabled.number.value.compare(0))
                continue;
            auto condition = cell(r, 2);
            auto value = book.value(condition);
            if (value.type == Value::Boolean && value.number.value.compare(0))
                continue;
            auto message = value.type == Value::Boolean ? qs(book.display(cell(r, 3)))
                                                        : QString("Enter a Boolean condition.");
            messages << "Checks." + qs(label(condition.pos)) + " · " +
                            qs(book.display(cell(r, 1))) + " · " + message + "  " +
                            qs(book.source(condition));
        }
    }
    return messages.join("\n");
}
bool Grid::sketchEnabled() const {
#ifdef THICKMARKS_SKETCH
    return true;
#else
    return false;
#endif
}
std::string Grid::sketchId() const {
    return hasSketch() ? book.project.documents.at(sketchIndex).info.id : std::string{};
}
QObject* Grid::sketchBridge() {
#ifdef THICKMARKS_SKETCH
    if (!sketchId().empty()) {
        if (!bridge)
            bridge = new SketchBridge(this);
        return bridge;
    }
#endif
    return nullptr;
}
void Grid::flushSketch(QJSValue callback) {
#ifdef THICKMARKS_SKETCH
    if (bridge && !sketchId().empty()) {
        bridge->flush([callback] { callback.call(); });
        return;
    }
#endif
    callback.call();
}
Grid::Grid() {
    book.project.add("Scratchpad");
#ifdef THICKMARKS_SKETCH
    connect(this, &Grid::viewChanged, this, [this] {
        if (bridge)
            bridge->attach();
    });
#endif
    connect(this, &Grid::tabChanged, this, [this] {
        cachedView.reset();
        emit viewChanged();
    });
    connect(this, &Grid::edited, this, [this] {
        cachedView.reset();
        emit viewChanged();
    });
}
void Grid::guarded(const std::function<void()>& fn) {
    try {
        fn();
    } catch (const std::exception& e) {
        emit failed(QString::fromUtf8(e.what()));
    }
}
void Grid::load(Project p, bool project) {
    Book next(std::move(p));
    projectPath.clear();
    if (cad)
        cad->reset();
#ifdef THICKMARKS_SKETCH
    if (bridge)
        bridge->reset();
#endif
    beginResetModel();
    cachedView.reset();
    book = std::move(next);
    native = project;
    undo.clear();
    redo.clear();
    origin = {};
    cutting = false;
    selectTab(0);
    reset();
    endResetModel();
    emit tabChanged();
    emit selectionChanged();
    emit tabActivated();
}
void Grid::promote() {
    if (!native) {
        native = true;
        emit tabChanged();
    }
}
void Grid::reset() {
    viewIndex = -1;
    viewSort.clear();
    viewFilter.clear();
    hideDone = false;
    cursor = anchor = {};
    sort = -1;
    query.clear();
    order.clear();
}
void Grid::selectTab(int i) {
    tab = i;
    auto& docs = book.project.documents;
    auto& ids = book.project.tabs.at(i);
    primary = padIndex = sketchIndex = -1;
    for (int j = 0; j < int(docs.size()); ++j) {
        auto& d = docs[j];
        if (std::ranges::find(ids, d.info.id) == ids.end())
            continue;
        if (d.sheet)
            primary = j;
        else if (d.sketch)
            sketchIndex = j;
        else
            padIndex = j;
    }
    // The table always edits the sheet, even when other panes are present.
    if (primary < 0)
        primary = hasPad() ? padIndex : sketchIndex;
}
void Grid::activate(int i) {
    if (i < 0 || i >= int(book.project.tabs.size()))
        return;
    beginResetModel();
    selectTab(i);
    reset();
    endResetModel();
    emit tabChanged();
    emit selectionChanged();
    emit tabActivated();
}
void Grid::add(bool spreadsheet) {
    addItem(spreadsheet ? "spreadsheet" : "scratchpad");
}
void Grid::addSketch() {
    if (sketchEnabled())
        addItem("sketch");
}
void Grid::addItem(QString type) {
    guarded([&] {
        auto& project = book.project;
        auto prefix = type == "sketch"        ? "Sketch "
                      : type == "spreadsheet" ? "Sheet "
                                              : "Scratchpad ";
        QString name;
        for (int i = 1;; ++i) {
            name = prefix + QString::number(i);
            if (std::ranges::none_of(project.documents,
                                     [&](auto& d) { return qs(d.info.name) == name; }))
                break;
        }
        if (type == "sketch")
            project.addSketch(name.toStdString());
        else
            project.add(name.toStdString(), type == "spreadsheet");
        native = true;
        undo.clear();
        redo.clear();
        book.rebuild();
        activate(int(project.tabs.size()) - 1);
        emit edited();
    });
}
void Grid::rename(QString s) {
    renameItem(qs(active().info.id), s);
}
void Grid::renameItem(QString id, QString s) {
    guarded([&] {
        structural([&] {
            book.rename(id.toStdString(), s.trimmed().toStdString());
            native = true;
        });
    });
}
void Grid::arrange(QString id, bool separate) {
    guarded([&] {
        auto& p = book.project;
        auto key = id.toStdString();
        auto dest = separate ? p.moveItem(key, p.tabs.size(), tab) : p.moveItem(key, tab);
        native = true;
        activate(int(dest));
        emit edited();
    });
}
void Grid::shareItem(QString id, bool show) {
    guarded([&] {
        auto dest = book.project.setMember(id.toStdString(), tab, show);
        activate(int(dest));
        emit edited();
    });
}
void Grid::openSolo(QString id) {
    guarded([&] {
        auto& p = book.project;
        auto key = id.toStdString();
        auto it = std::ranges::find(p.tabs, Project::Tab{key});
        if (it != p.tabs.end()) {
            activate(int(it - p.tabs.begin()));
            return;
        }
        auto dest = p.setMember(key, p.tabs.size(), true);
        activate(int(dest));
        emit edited();
    });
}
void Grid::reorder(int to) {
    if (to < 0 || to >= int(book.project.tabs.size()) || to == tab)
        return;
    book.project.moveTab(tab, to);
    tab = to;
    native = true;
    emit tabChanged();
    emit edited();
}
QStringList Grid::tabs() const {
    QStringList list;
    std::map<std::string, QString> titles;
    for (auto& d : book.project.documents) {
        auto name = qs(d.info.name);
        if (d.sketch && !name.startsWith("Sketch ", Qt::CaseInsensitive))
            name.prepend(QStringLiteral("Sketch \u00b7 "));
        titles.emplace(d.info.id, name);
    }
    for (auto& group : book.project.tabs) {
        QStringList names;
        for (auto& id : group)
            names << titles.at(id);
        list << names.join("  +  ");
    }
    return list;
}
QVariantList Grid::items() const {
    QVariantList result;
    std::map<std::string, QVariantList> membership;
    for (int i = 0; i < int(book.project.tabs.size()); ++i)
        for (auto& id : book.project.tabs[i])
            membership[id].append(i);
    auto& ids = book.project.tabs.at(tab);
    for (auto& d : book.project.documents) {
        bool here = std::ranges::find(ids, d.info.id) != ids.end();
        bool available = d.sheet ? !isSheet() : d.sketch ? !hasSketch() : !hasPad();
        result << QVariantMap{{"id", qs(d.info.id)},
                              {"name", qs(d.info.name)},
                              {"kind", d.sheet    ? "Sheet"
                                       : d.sketch ? "Sketch"
                                                  : "Scratchpad"},
                              {"here", here},
                              {"tabs", membership[d.info.id]},
                              {"available", available}};
    }
    return result;
}
QStringList Grid::suggestions() const {
    QStringList list;
    for (auto& f : functions())
        list << qs(std::string(f.name)) + "(";
    for (auto& d : book.project.documents)
        for (auto& [key, name] : d.meta.aliases)
            list << qs((d.info.id == active().info.id ? "" : qualifier(d.info.name)) + name);
    return list;
}
int Grid::rowCount(const QModelIndex& index) const {
    if (index.isValid() || !isSheet())
        return 0;
    return sort >= 0 || !query.isEmpty() ? int(order.size())
                                         : std::max(100, active().sheet->rows() + 20);
}
int Grid::columnCount(const QModelIndex& index) const {
    return index.isValid() || !isSheet() ? 0 : std::max(26, active().sheet->cols() + 5);
}
int Grid::source(int r) const {
    return r >= 0 && r < int(order.size()) ? order[r] : r;
}
Cell Grid::cell(Pos p) const {
    return {active().info.id, {source(p.row), p.col}};
}
QHash<int, QByteArray> Grid::roleNames() const {
    auto roles = QAbstractTableModel::roleNames();
    roles[Qt::UserRole] = "counterGoal";
    return roles;
}
QVariant Grid::data(const QModelIndex& idx, int role) const {
    if (!idx.isValid() || !isSheet())
        return {};
    auto k = cell({idx.row(), idx.column()});
    if (role == Qt::DisplayRole)
        return qs(book.display(k));
    if (role == Qt::EditRole)
        return qs(book.source(k));
    if (role == Qt::UserRole)
        return book.value(k).total.value_or(-1);
    return {};
}
QVariant Grid::headerData(int i, Qt::Orientation orientation, int role) const {
    if (role != Qt::DisplayRole)
        return {};
    return orientation == Qt::Horizontal ? qs(column(i)) : QString::number(source(i) + 1);
}
QVariantMap Grid::info() const {
    if (!isSheet())
        return {};
    auto k = cell(cursor);
    auto key = label(k.pos);
    auto& d = active();
    auto v = book.value(k);
    auto f = d.meta.formats.contains(key) ? d.meta.formats.at(key) : book.project.defaults;
    QVariantMap m{{"row", cursor.row},
                  {"col", cursor.col},
                  {"top", std::min(anchor.row, cursor.row)},
                  {"bottom", std::max(anchor.row, cursor.row)},
                  {"left", std::min(anchor.col, cursor.col)},
                  {"right", std::max(anchor.col, cursor.col)},
                  {"address", qs(key)},
                  {"alias", d.meta.aliases.contains(key) ? qs(d.meta.aliases.at(key)) : ""},
                  {"source", qs(book.source(k))},
                  {"counter", v.total.has_value()},
                  {"canCount", d.info.formulas && !v.total && v.type == Value::Numeric &&
                                   Value::counterGoal(v.number).has_value()},
                  {"formulas", d.info.formulas},
                  {"unit", qs(f.unit)},
                  {"divisions", f.divisions},
                  {"rounding", f.rounding},
                  {"result", qs(book.display(k))},
                  {"empty", !rowCount()}};
    if (v.type == Value::Fault)
        m["error"] = QString("Bytes %1–%2 · %3")
                         .arg(v.error.offset + 1)
                         .arg(v.error.offset + std::max(size_t(1), v.error.length))
                         .arg(qs(v.error.message));
    if (v.type == Value::Numeric && v.number.dim == Dimension{1})
        try {
            auto& q = v.number;
            auto t = tape(q, f.divisions, Rounding(f.rounding));
            auto base = t.mark.rounded(Rounding::Down);
            auto n = numerator(*base.exact());
            QStringList labels;
            for (int j = -10; j <= 10; ++j)
                labels << qs(Integer(n + j).str());
            m["labels"] = labels;
            m["offset"] = (t.mark - base).decimal().convert_to<double>();
            m["delta"] = t.difference.decimal().convert_to<double>();
            m["between"] = bool(t.difference.compare(0));
            m["mark"] = qs(fractional(*t.mark.exact()));
            m["exact"] = qs(format(q, "in"));
            m["decimal"] = qs(format(q, "decimal-in"));
            m["metric"] = qs(format(q, "mm", true));
        } catch (const std::exception& e) {
            m["error"] = QString::fromUtf8(e.what());
        }
    return m;
}
void Grid::select(int r, int c, bool extend) {
    if (!rowCount())
        return;
    cursor = {std::clamp(r, 0, rowCount() - 1), std::clamp(c, 0, columnCount() - 1)};
    if (!extend)
        anchor = cursor;
    emit selectionChanged();
}
void Grid::go(QString name) {
    if (auto p = active().lookup(name.toStdString())) {
        if (order.empty())
            select(p->row, p->col);
        else if (auto it = std::ranges::find(order, p->row); it != order.end())
            select(int(it - order.begin()), p->col);
    }
}
void Grid::refresh() {
    order.clear();
    if (!isSheet() || (query.isEmpty() && sort < 0))
        return;
    auto& s = *active().sheet;
    auto text = [&](int r, int c) { return qs(book.display({active().info.id, {r, c}})); };
    for (int r = 0; r < s.rows(); ++r) {
        bool show = query.isEmpty();
        for (int c = 0; !show && c < s.cols(); ++c)
            show = text(r, c).contains(query, Qt::CaseInsensitive);
        if (show)
            order.push_back(r);
    }
    if (sort >= 0)
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            auto x = book.value({active().info.id, {a, sort}}),
                 y = book.value({active().info.id, {b, sort}});
            auto& u = x.number.dim;
            auto& v = y.number.dim;
            auto group = std::tie(x.type, u.length, u.time, u.mass, u.current, u.currency, u.angle);
            auto other = std::tie(y.type, v.length, v.time, v.mass, v.current, v.currency, v.angle);
            int n = group != other             ? (group < other ? -1 : 1)
                    : x.type == Value::Numeric ? x.number.value.compare(y.number.value)
                                               : x.display().compare(y.display());
            return descending ? n > 0 : n < 0;
        });
}
void Grid::filter(QString s) {
    beginResetModel();
    query = s;
    refresh();
    cursor = anchor = {};
    endResetModel();
    emit selectionChanged();
}
void Grid::publish() {
    if (sort >= 0 || !query.isEmpty()) {
        beginResetModel();
        refresh();
        endResetModel();
        select(cursor.row, cursor.col);
    } else {
        for (auto& k : book.changed)
            if (k.sheet == active().info.id) {
                auto idx = index(k.pos.row, k.pos.col);
                emit dataChanged(idx, idx);
            }
    }
    emit selectionChanged();
    emit sheetValuesChanged();
    emit edited();
}
void Grid::apply(const std::vector<Edit>& edits) {
    if (edits.empty())
        return;
    int before = rowCount(), cols = columnCount();
    auto oldRows = active().sheet->rows();
    auto back = book.apply(edits);
    if (active().sheet->rows() != oldRows)
        identifyRows(active());
    if (back.empty())
        return;
    if (cutting) {
        origin = {};
        cutting = false;
    }
    undo.push_back({std::move(back)});
    redo.clear();
    if (before != rowCount() || cols != columnCount()) {
        beginResetModel();
        endResetModel();
    }
    publish();
}
void Grid::structural(const std::function<void()>& fn) {
    auto snapshot = book.project.archive();
    std::map<std::string, std::string> previous;
    for (auto& d : book.project.documents)
        if (!d.sheet && !d.sketch)
            previous[d.info.id] = d.text;
    try {
        fn();
    } catch (...) {
        book = Book(Project::read(snapshot));
        throw;
    }
    std::map<std::string, std::string> rewritten;
    for (auto& d : book.project.documents)
        if (!d.sheet && !d.sketch && previous[d.info.id] != d.text)
            rewritten[d.info.id] = d.text;
    origin = {};
    cutting = false;
    undo.push_back({{}, std::move(snapshot), std::move(rewritten)});
    redo.clear();
    beginResetModel();
    refresh();
    endResetModel();
    emit tabChanged();
    emit selectionChanged();
    emit edited();
}
void Grid::history(bool forward) {
    guarded([&] {
        auto& from = forward ? redo : undo;
        auto& to = forward ? undo : redo;
        if (from.empty())
            return;
        origin = {};
        cutting = false;
        auto& entry = from.back();
        if (!entry.snapshot.empty()) {
            auto snapshot = book.project.archive();
            Book previous(Project::read(entry.snapshot));
            std::map<std::string, std::string> rewritten;
            for (auto& d : previous.project.documents)
                if (!d.sheet && !d.sketch) {
                    auto& now = book.doc(d.info.id).text;
                    auto it = entry.afterPads.find(d.info.id);
                    if (it == entry.afterPads.end())
                        d.text = now;
                    else if (it->second == now)
                        rewritten[d.info.id] = d.text;
                    else
                        throw std::invalid_argument("This edit also changed scratchpad references. "
                                                    "Undo later scratchpad changes first.");
                }
            // Drawing history belongs to Excalidraw. A sheet undo must not roll back later ink.
            for (auto& d : previous.project.documents)
                if (d.sketch)
                    d.sketch->scene = book.doc(d.info.id).sketch->scene;
            // Rearranging panes is independent of spreadsheet undo.
            previous.project.tabs = book.project.tabs;
            beginResetModel();
            book = std::move(previous);
            refresh();
            endResetModel();
            to.push_back({{}, std::move(snapshot), std::move(rewritten)});
            emit tabChanged();
        } else {
            int before = rowCount(), cols = columnCount();
            to.push_back({book.apply(entry.edits)});
            if (before != rowCount() || cols != columnCount()) {
                beginResetModel();
                endResetModel();
            }
        }
        from.pop_back();
        publish();
    });
}
void Grid::commit(QString s) {
    if (rowCount())
        guarded([&] { apply({book.input(cell(cursor), s.toStdString())}); });
}
void Grid::stepCounter(int row, int column, int delta) {
    if (row < 0 || row >= rowCount() || column < 0 || column >= columnCount())
        return;
    guarded([&] {
        auto key = cell({row, column});
        auto action = delta == 0  ? Book::Step::Reset
                      : delta > 0 ? Book::Step::Add
                                  : Book::Step::Subtract;
        auto edit = book.step(key, action);
        select(row, column);
        apply({edit});
    });
}
void Grid::alias(QString s) {
    guarded([&] {
        structural([&] {
            book.alias(cell(cursor), s.trimmed().toStdString());
            native = true;
        });
    });
}
void Grid::formatCells(QString unit, int divisions, int mode, bool defaults) {
    guarded([&] {
        structural([&] {
            Display style{unit.toStdString(), divisions, mode};
            if (defaults)
                book.project.defaults = style;
            else
                for (int r = std::min(anchor.row, cursor.row);
                     r <= std::max(anchor.row, cursor.row); ++r)
                    for (int c = std::min(anchor.col, cursor.col);
                         c <= std::max(anchor.col, cursor.col); ++c)
                        active().meta.formats[label(cell({r, c}).pos)] = style;
            native = true;
        });
    });
}
void Grid::find(QString needle, QString replacement, bool replace) {
    if (needle.isEmpty() || !isSheet())
        return;
    guarded([&] {
        auto& s = *active().sheet;
        int rows = query.isEmpty() && sort < 0 ? s.rows() : int(order.size());
        int n = rows * s.cols();
        std::vector<Edit> edits;
        for (int i = 1; i <= n; ++i) {
            int j = (cursor.row * s.cols() + cursor.col + i) % n;
            Pos p{j / s.cols(), j % s.cols()};
            auto k = cell(p);
            QString str = qs(book.source(k));
            if (!str.contains(needle, Qt::CaseInsensitive))
                continue;
            if (!replace) {
                select(p.row, p.col);
                return;
            }
            edits.push_back(
                book.input(k, str.replace(needle, replacement, Qt::CaseInsensitive).toStdString()));
        }
        apply(edits);
    });
}
void Grid::action(QString op) {
    if (!isSheet())
        return;
    guarded([&] {
        auto& d = active();
        int top = std::min(anchor.row, cursor.row), left = std::min(anchor.col, cursor.col);
        int rows = std::abs(anchor.row - cursor.row) + 1,
            cols = std::abs(anchor.col - cursor.col) + 1;
        auto k = cell({top, left});
        if (op == "formulas") {
            structural([&] {
                d.info.formulas = !d.info.formulas;
                book.rebuild();
            });
            return;
        }
        if (op == "sort" || op == "reverse" || op == "unsort") {
            sort = op == "unsort" ? -1 : cursor.col;
            descending = op == "reverse";
            filter(query);
            return;
        }
        if (!rowCount())
            return;
        if (op == "left" || op == "right") {
            int dest = cursor.col + (op == "left" ? -1 : 1);
            structural([&] { book.moveColumn(k.sheet, cursor.col, dest); });
            select(cursor.row, dest);
            return;
        }
        if (op.startsWith("insert") || op.startsWith("delete")) {
            bool row = op.endsWith("row");
            structural([&] {
                book.structure(k.sheet, row, row ? k.pos.row : k.pos.col, op.startsWith("delete"));
                identifyRows(active());
            });
            return;
        }
        if (op == "copy" || op == "cut") {
            if (op == "cut" && (sort >= 0 || !query.isEmpty()))
                throw std::invalid_argument("Clear sorting and filters before cutting cells");
            clipboard = qs(Sheet::serialize(
                rows, [&](int) { return cols; },
                [&](Pos p) { return d.sheet->raw(cell({top + p.row, left + p.col}).pos); },
                {"\t"}));
            QGuiApplication::clipboard()->setText(clipboard);
            origin = k;
            cutting = op == "cut";
            return;
        }
        std::vector<Edit> list;
        if (op == "paste") {
            auto text = QGuiApplication::clipboard()->text();
            Sheet input(text.toStdString(), {"\t"});
            bool local = text == clipboard && !origin.sheet.empty();
            if (local && cutting) {
                if (k.sheet != origin.sheet || !order.empty())
                    throw std::invalid_argument("Move within one unsorted, unfiltered sheet");
                structural([&] { book.move(origin, k.pos, input.rows(), input.cols()); });
                origin = {};
                cutting = false;
                return;
            }
            for (int r = 0; r < input.rows(); ++r)
                for (int c = 0; c < input.cols(); ++c) {
                    auto raw = input.raw({r, c});
                    if (local)
                        raw = Book::copied(
                            raw, {k.pos.row - origin.pos.row, k.pos.col - origin.pos.col});
                    if (!order.empty() && top + r >= rowCount())
                        throw std::invalid_argument("Paste exceeds visible rows");
                    auto target = cell({top + r, left + c});
                    if (d.info.formulas && CounterField::wraps(raw))
                        raw = CounterField{raw, 0}.encode();
                    list.push_back({target, std::move(raw)});
                }
        } else if (op == "clear" || op == "fill") {
            for (int r = 0; r < rows; ++r)
                for (int c = 0; c < cols; ++c) {
                    auto key = cell({top + r, left + c});
                    list.push_back({key, op == "clear"
                                             ? ""
                                             : Book::copied(d.sheet->raw({k.pos.row, left + c}),
                                                            {key.pos.row - k.pos.row, 0})});
                }
        }
        apply(list);
    });
}
std::string Grid::evaluatedCsv() const {
    auto& s = *active().sheet;
    return Sheet::serialize(
        s.rows(), [&](int) { return s.cols(); },
        [&](Pos p) {
            auto v = book.value({active().info.id, p});
            if (v.type == Value::Numeric && v.number.dim == Dimension{1})
                return v.number.in("in").decimal().str(16, std::ios_base::fmtflags(0));
            return v.display();
        },
        {});
}
} // namespace thickmarks
