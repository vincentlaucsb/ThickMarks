#include "grid.hpp"
#include <algorithm>
#include <thickmarks/views.hpp>
namespace thickmarks {
namespace {
QString qs(const std::string& s) {
    return QString::fromStdString(s);
}
} // namespace
void Grid::setView(int index) {
    viewIndex = index >= 0 && index < int(active().meta.views.size()) ? index : -1;
    viewSort.clear();
    viewFilter.clear();
    hideDone = false;
    cachedView.reset();
    emit viewChanged();
}
void Grid::mapView(QString name, QString type, QVariantMap columns, bool header, bool add) {
    guarded([&] {
        Mapping mapping;
        for (auto it = columns.begin(); it != columns.end(); ++it)
            if (it.value().toInt() >= 0)
                mapping[it.key().toStdString()] = it.value().toInt();
        structural([&] {
            thickmarks::mapView(active(), name.trimmed().toStdString(), type.toStdString(), mapping,
                                header, add);
            native = true;
            book.rebuild();
        });
        auto& list = active().meta.views;
        setView(
            int(std::ranges::find(list, name.trimmed().toStdString(), &View::name) - list.begin()));
    });
}
void Grid::options(QString sortBy, bool hide, QString filter) {
    viewSort = sortBy;
    hideDone = hide;
    viewFilter = filter;
    cachedView.reset();
    emit viewChanged();
}
void Grid::editItem(QString row, QString role, QString text) {
    guarded([&] {
        Projection p(book, active(), active().meta.views.at(viewIndex));
        apply({p.edit(row.toStdString(), role.toStdString(), text.toStdString())});
    });
}
void Grid::itemAction(QString row, QString op) {
    guarded([&] {
        auto& view = active().meta.views.at(viewIndex);
        Projection p(book, active(), view);
        auto key = row.toStdString();
        if (op == "up" || op == "down") {
            auto i = std::ranges::find(p.order, key) - p.order.begin();
            auto j = i + (op == "down" ? 1 : -1);
            if (i >= int(p.order.size()) || j < 0 || j >= int(p.order.size()))
                return;
            structural([&] {
                std::swap(p.order[i], p.order[j]);
                view.order = p.order;
            });
        } else if (op == "resetAll") {
            std::vector<Edit> edits;
            for (auto& id : p.order) {
                auto state = p.progress(id);
                if (!state.computed && state.error.empty() && state.done)
                    edits.push_back(p.count(id, "reset"));
            }
            apply(edits);
        } else
            apply({p.count(key, op.toStdString())});
    });
}
QVariantMap Grid::workshop() const {
    if (!cachedView)
        cachedView = buildView();
    return *cachedView;
}
QVariantMap Grid::buildView() const {
    if (!isSheet())
        return {};
    auto& d = active();
    QStringList names{"Grid"}, headers{"—"};
    for (auto& v : d.meta.views)
        names << qs(v.name);
    QVariantMap guesses;
    for (int i = 0; i < d.sheet->cols(); ++i) {
        auto label = qs(d.sheet->raw({0, i}));
        headers << qs(column(i)) + "   " + label.left(34);
        auto key = label.trimmed().toLower();
        if (key == "part" || key == "task" || key == "item")
            key = "label";
        guesses[key] = i + 1;
    }
    int index = viewIndex < int(d.meta.views.size()) ? viewIndex : -1;
    QVariantMap result{
        {"names", names}, {"headers", headers}, {"index", index}, {"guesses", guesses}};
    if (index < 0)
        return result;
    try {
        auto& view = d.meta.views[index];
        Projection p(book, d, view);
        result["type"] = qs(view.type);
        QVariantList items;
        qint64 total = 0, done = 0, review = 0;
        std::map<std::string, QString> groups;
        for (auto& row : p.order) {
            QVariantMap item{{"id", qs(row)}};
            for (auto& [role, col] : p.columns) {
                item[qs(role)] = qs(p.text(row, role));
                item[qs(role) + "Computed"] = d.sheet->raw({p.rows.at(row), col}).starts_with('=');
            }
            auto state = p.progress(row);
            item["done"] = state.done;
            item["requiredCount"] = state.required;
            item["dimensions"] = qs(state.description);
            item["warning"] = qs(state.warning);
            item["error"] = qs(state.error);
            item["computed"] = state.computed;
            item["complete"] = state.complete();
            if (!state.error.empty() || !state.warning.empty())
                ++review;
            else
                done += state.done;
            total += state.required;
            if (hideDone && state.complete())
                continue;
            if (viewSort == "fence" && !state.fence.empty()) {
                auto& group = groups[state.fence];
                if (group.isEmpty())
                    group = qs(format(book.value(p.target(row, "length")).number, "in"));
                item["fence"] = group;
            }
            if (!viewFilter.isEmpty() &&
                !item["label"].toString().contains(viewFilter, Qt::CaseInsensitive))
                continue;
            items << item;
        }
        if (!viewSort.isEmpty())
            std::stable_sort(items.begin(), items.end(), [&](auto& a, auto& b) {
                return a.toMap().value(viewSort).toString() < b.toMap().value(viewSort).toString();
            });
        result["items"] = items;
        result["summary"] = QString("%1 of %2 %3")
                                .arg(done)
                                .arg(total)
                                .arg(view.type == "cutlist" ? "cut" : "done") +
                            (review ? QString("   ·   %1 to review").arg(review) : QString());
        result["sort"] = viewSort;
    } catch (const std::exception& e) {
        result["error"] = QString::fromUtf8(e.what());
    }
    return result;
}
} // namespace thickmarks
