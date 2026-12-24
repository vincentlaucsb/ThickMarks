#include "sketch.hpp"
#include "grid.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QResource>
#include <QtConcurrent/QtConcurrentRun>
#include <QtWebEngineCore/QWebEngineUrlRequestInfo>
#include <QtWebEngineCore/QWebEngineUrlRequestInterceptor>
#include <QtWebEngineQuick/QQuickWebEngineProfile>
#include <thickmarks/views.hpp>
namespace thickmarks {
namespace {
class LocalAssets final : public QWebEngineUrlRequestInterceptor {
  public:
    using QWebEngineUrlRequestInterceptor::QWebEngineUrlRequestInterceptor;
    void interceptRequest(QWebEngineUrlRequestInfo& request) override {
        const QUrl url = request.requestUrl();
        bool local =
            url.scheme() == "qrc" && url.authority().isEmpty() &&
            (url.path().startsWith("/sketch/") || url.path() == "/qtwebchannel/qwebchannel.js");
        if (request.resourceType() == QWebEngineUrlRequestInfo::ResourceTypeMainFrame)
            local = url == QUrl("qrc:///sketch/index.html");
        if (!local || request.requestMethod() != "GET")
            request.block(true);
    }
};
QString json(const QJsonObject& o) {
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}
} // namespace
SketchBridge::SketchBridge(Grid* g) : QObject(g), grid(*g) {
    auto* profile = QQuickWebEngineProfile::defaultProfile();
    profile->setOffTheRecord(true);
    profile->setUrlRequestInterceptor(new LocalAssets(profile));
    if (!QFile::exists(":/sketch/index.html"))
        QResource::registerResource(QCoreApplication::applicationDirPath() + "/sketch.rcc");
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, this, &SketchBridge::refresh);
    connect(g, &Grid::edited, this, [this] { timer.start(0); });
    connect(g, &Grid::selectionChanged, this, [this] {
        if (current(token))
            emit picked(grid.info().value("address").toString());
    });
}
SketchBridge::~SketchBridge() {
    reset();
}
void SketchBridge::reset() {
    if (stop)
        *stop = true;
    pending = {};
    token.clear();
    last = {};
}
bool SketchBridge::available() const {
    return QFile::exists(":/sketch/index.html");
}

namespace {
bool validId(QString id) {
    static const QRegularExpression pattern("^[a-zA-Z0-9_-]{1,128}$");
    return pattern.match(id).hasMatch();
}
bool bounded(const QJsonValue& v) {
    return v.isDouble() && std::abs(v.toDouble()) <= 1e6;
}
bool points(const QJsonArray& a, std::vector<InkPoint>* out = nullptr) {
    if (a.isEmpty() || a.size() > 50000)
        return false;
    for (auto p : a) {
        auto pair = p.toArray();
        if (pair.size() != 2 || !bounded(pair[0]) || !bounded(pair[1]))
            return false;
        if (out)
            out->push_back({float(pair[0].toDouble()), float(pair[1].toDouble())});
    }
    return true;
}
bool validScene(const QString& data) {
    if (data.size() > 8 * 1024 * 1024)
        return false;
    auto bytes = data.toUtf8();
    if (bytes.size() > 8 * 1024 * 1024)
        return false;
    auto doc = QJsonDocument::fromJson(bytes).object();
    if (!doc["elements"].isArray() || !doc["order"].isArray())
        return false;
    QSet<QString> ids, ink;
    const QStringList types = {"freedraw", "rectangle", "line", "arrow",
                               "ellipse",  "diamond",   "text"};
    for (auto e : doc["elements"].toArray()) {
        auto o = e.toObject();
        auto id = o["id"].toString();
        if (!validId(id) || ids.contains(id) || ids.size() >= 10000 ||
            !types.contains(o["type"].toString()) || !o["link"].toString().isEmpty() ||
            o["isDeleted"].toBool())
            return false;
        ids.insert(id);
        for (const char* field : {"x", "y", "width", "height", "angle"})
            if (!bounded(o[field]))
                return false;
        if (o["type"] == "freedraw")
            ink.insert(id);
        if ((o.contains("points") || o["type"] == "freedraw") && !points(o["points"].toArray()))
            return false;
    }
    for (auto id : doc["order"].toArray())
        if (!ink.remove(id.toString()))
            return false;
    return ink.isEmpty();
}
} // namespace
bool SketchBridge::current(const QString& s) const {
    return !s.isEmpty() && s == token &&
           (grid.isSheet() ? grid.active().info.id : std::string{}) == sheet &&
           grid.sketchId() == sketch;
}
void SketchBridge::attach() {
    if (current(token))
        return;
    reset();
    if (!grid.sketchId().empty())
        ready();
}
void SketchBridge::mounted(QString s) {
    if (current(s))
        emit canvasReady();
}
void SketchBridge::ready() {
    reset();
    sketch = grid.sketchId();
    if (sketch.empty())
        return;
    sheet = grid.isSheet() ? grid.active().info.id : std::string{};
    auto data = QString::fromStdString(grid.drawing().scene);
    if (!validScene(data)) {
        emit grid.failed("Unsupported or damaged sketch. The saved scene is preserved.");
        return;
    }
    token = QString::fromStdString(newId());
    emit opened(token, data);
    refresh();
}
void SketchBridge::pick(QString s) {
    if (current(s) && !sheet.empty())
        emit showGrid();
}
void SketchBridge::flush(std::function<void()> fn) {
    if (!current(token)) {
        fn();
        return;
    }
    if (pending)
        return;
    pending = std::move(fn);
    emit requestFlush(++flushId);
    QTimer::singleShot(4000, this, [this, id = flushId] {
        if (id == flushId && pending) {
            pending = {};
            emit grid.failed("Sketch is not responding. Finish the stroke and try again.");
        }
    });
}
void SketchBridge::flushed(QString s, int serial, bool ok) {
    if (current(s) && serial == flushId && pending) {
        auto fn = std::exchange(pending, {});
        if (ok)
            QTimer::singleShot(0, this, std::move(fn));
        else
            emit grid.failed("Finish the stroke or undo the unsupported change first.");
    }
}
void SketchBridge::cancel(QString s) {
    if (current(s) && stop)
        *stop = true;
}
bool SketchBridge::scene(QString s, QString data) {
    if (!current(s) || !validScene(data))
        return false;
    auto& prior = grid.drawing().scene;
    auto next = data.toStdString();
    if (prior != next) {
        prior = std::move(next);
        cancel(s);
        emit grid.edited();
    }
    return true;
}
void SketchBridge::recognize(QString s, int revision, QString data) {
    if (!current(s) || data.size() > 1024 * 1024)
        return;
    cancel(s);
    InkBatch batch;
    auto a = QJsonDocument::fromJson(data.toUtf8()).array();
    if (a.isEmpty() || a.size() > 256)
        return;
    QSet<QString> ids;
    auto doc = QJsonDocument::fromJson(QByteArray::fromStdString(grid.drawing().scene)).object();
    for (auto id : doc["order"].toArray())
        ids.insert(id.toString());
    for (auto item : a) {
        auto stroke = item.toObject();
        if (!ids.remove(stroke["id"].toString()) ||
            !points(stroke["points"].toArray(), &batch.emplace_back()))
            return;
    }
    stop = std::make_shared<std::atomic_bool>(false);
    ++requests;
    auto* watcher = new QFutureWatcher<InkResult>(this);
    connect(watcher, &QFutureWatcher<InkResult>::finished, this,
            [this, watcher, s, revision, flag = stop] {
                watcher->deleteLater();
                if (!current(s) || *flag)
                    return;
                auto r = watcher->result();
                QJsonArray words;
                for (auto& w : r.words) {
                    QJsonArray candidates;
                    for (auto& candidate : w.candidates)
                        candidates.append(QString::fromStdString(candidate));
                    words.append(QJsonObject{{"options", candidates},
                                             {"box", QJsonArray{w.x, w.y, w.width, w.height}}});
                }
                emit result(revision, json({{"text", QString::fromStdString(r.phrase())},
                                            {"words", words},
                                            {"note", QString::fromStdString(r.message)}}));
            });
    watcher->setFuture(QtConcurrent::run(
        [batch = std::move(batch), flag = stop] { return recognizeInk(batch, *flag); }));
}

namespace {
QString qs(const std::string& s) {
    return QString::fromStdString(s);
}
bool vacant(const Document& d, Pos p) {
    return d.sheet->raw(p).empty() && !d.meta.identities.contains(label(p));
}
} // namespace
QVariantMap SketchBridge::preview(QString s, QString target, bool create) {
    if (!current(s) || target.size() > 160)
        return {};
    if (sheet.empty())
        return {{"needsSheet", true}};
    auto& d = grid.active();
    if (create) {
        if (target.isEmpty()) {
            int r = d.sheet->rows();
            while (r < 1048576 && (!vacant(d, {r, 0}) || !vacant(d, {r, 1})))
                ++r;
            if (r >= 1048576)
                return {};
            target = qs(label({r, 0}) + "," + label({r, 1}));
        }
        auto pair = target.split(',');
        if (pair.size() != 2)
            return {};
        auto a = address(pair[0].trimmed().toStdString());
        auto b = address(pair[1].trimmed().toStdString());
        if (!a || !b || a->pos == b->pos || !vacant(d, a->pos) || !vacant(d, b->pos))
            return {};
        return {{"pair", target}, {"address", qs(label(b->pos))}, {"labelCell", qs(label(a->pos))}};
    }
    if (auto p = d.lookup(target.trimmed().toStdString()))
        return {{"address", qs(label(*p))}, {"value", qs(grid.book.display({sheet, *p}))}};
    return {};
}
QString SketchBridge::linkCell(QString s, QString request) {
    if (!current(s) || request.size() > 65536)
        return "Select the label again.";
    if (sheet.empty())
        return "Use Combine to bring a sheet into this tab.";
    auto o = QJsonDocument::fromJson(request.toUtf8()).object();
    auto name = o["label"].toString().trimmed(), target = o["target"].toString();
    auto id = o["id"].toString().toStdString();
    if (name.isEmpty() || name.size() > 160 || name.contains(QChar::Null) || name.contains('\n') ||
        name.contains('\r'))
        return "Enter a single label.";
    bool create = o["create"].toBool();
    if (!o["create"].isBool() || !o["id"].isString() || target.isEmpty())
        return "Choose a cell.";
    if (create && name.startsWith('='))
        return "Choose a text label without a leading = sign.";
    auto checked = preview(s, target, create);
    if (checked.isEmpty())
        return "Check the address. New parameter cells must both be unused.";
    auto& d = grid.active();
    auto& drawing = grid.drawing();
    auto& links = drawing.bindings;
    auto it = std::ranges::find(links, id, &InkBinding::id);
    if (!id.empty() && it == links.end())
        return "This link has changed.";
    if (id.empty() && links.size() >= 1024)
        return "Too many links in this sketch.";
    std::vector<std::string> strokes;
    QSet<QString> ink;
    for (auto item : QJsonDocument::fromJson(QByteArray::fromStdString(drawing.scene))
                         .object()["order"]
                         .toArray())
        ink.insert(item.toString());
    for (auto v : o["strokes"].toArray()) {
        if (!ink.remove(v.toString()) || strokes.size() >= 256)
            return "Select the strokes again.";
        strokes.push_back(v.toString().toStdString());
    }
    if (strokes.empty() || (!id.empty() && it->strokes != strokes))
        return "Select the same strokes again.";
    const auto key = checked["address"].toString().toStdString();
    try {
        grid.structural([&] {
            if (create) {
                auto pos = address(checked["labelCell"].toString().toStdString())->pos;
                grid.book.apply({{{sheet, pos}, name.toStdString()}});
                identifyRows(d);
            }
            auto& cell = d.meta.identities[key];
            if (cell.empty())
                cell = newId();
            if (id.empty())
                links.push_back({newId(), sketch, sheet, cell, name.toStdString(), strokes});
            else {
                it->sheet = sheet;
                it->cell = cell;
                it->label = name.toStdString();
            }
        });
        if (create) {
            grid.filter({});
            grid.go(qs(key));
            emit showGrid();
        }
    } catch (const std::exception& error) {
        return QString::fromUtf8(error.what());
    }
    return {};
}
QString SketchBridge::unlink(QString s, QString id) {
    if (!current(s) || id.size() > 64)
        return "Select the label again.";
    auto& links = grid.drawing().bindings;
    auto it = std::ranges::find(links, id.toStdString(), &InkBinding::id);
    if (it == links.end())
        return "This link has changed.";
    try {
        grid.structural([&] { links.erase(it); });
    } catch (const std::exception& e) {
        return QString::fromUtf8(e.what());
    }
    return {};
}
void SketchBridge::refresh() {
    if (!current(token))
        return;
    QJsonObject next, delta;
    // Stored links still resolve against their original sheet after a tab is split.
    std::map<std::string, std::map<std::string, std::string>> addresses;
    for (auto& link : grid.drawing().bindings) {
        auto& source = grid.book.doc(link.sheet);
        auto [index, added] = addresses.try_emplace(link.sheet);
        if (added)
            for (auto& [key, id] : source.meta.identities)
                index->second[id] = key;
        QJsonArray strokes;
        for (auto& id : link.strokes)
            strokes.append(qs(id));
        auto key = index->second[link.cell];
        auto value = key.empty() ? QStringLiteral("#REF!")
                                 : qs(grid.book.display({link.sheet, address(key)->pos}));
        QJsonObject entry{{"label", qs(link.label)},
                          {"strokes", strokes},
                          {"address", link.sheet == sheet ? qs(key) : QString{}},
                          {"source", qs(source.info.name + "." + key)},
                          {"value", value.left(1024)},
                          {"dx", link.dx},
                          {"dy", link.dy}};
        auto id = qs(link.id);
        next[id] = entry;
        if (last.value(id) != entry)
            delta[id] = entry;
    }
    for (auto id : last.keys())
        if (!next.contains(id))
            delta[id] = QJsonValue::Null;
    last = next;
    if (!delta.isEmpty())
        emit updates(json(delta));
}
} // namespace thickmarks
