#include "cad.hpp"
#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <algorithm>
#include <cmath>
#include <thickmarks/views.hpp>

namespace thickmarks {
namespace {
QString q(const std::string& s) {
    return QString::fromStdString(s);
}
QByteArray readFile(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 128 * 1024 * 1024)
        return {};
    auto data = f.readAll();
    return f.error() == QFile::NoError ? data : QByteArray{};
}
QByteArray digest(const QByteArray& data) {
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256);
}
QString python() {
    auto exe = qEnvironmentVariable("THICKMARKS_FREECAD_PYTHON");
#ifdef Q_OS_WIN
    if (exe.isEmpty()) {
        QDir dir(qEnvironmentVariable("ProgramFiles"));
        for (auto& name : dir.entryList({"FreeCAD*"}, QDir::Dirs, QDir::Name | QDir::Reversed)) {
            auto file = dir.filePath(name + "/bin/python.exe");
            if (QFile::exists(file))
                return file;
        }
    }
#endif
    return exe;
}
} // namespace
QObject* Grid::inspection() {
    if (!cad) {
        cad = new Cad(this);
        if (!projectPath.isEmpty() && book.project.inspection)
            cad->projectFile(projectPath, false);
    }
    return cad;
}
void Grid::projectFile(QString filename, bool saving) {
    projectPath = QFileInfo(filename).absoluteFilePath();
    if (cad && book.project.inspection)
        cad->projectFile(projectPath, saving);
}
void Cad::projectFile(QString filename, bool saving) {
    auto id = q(grid->book.project.id);
    if (saving) {
        journal.saveAs(filename, id);
        emit changed();
        return;
    }
    journal.open(filename, id);
    path = journal.model();
    base = journal.baseline();
    revision = journal.revision();
    if (!path.isEmpty())
        report("Linked model · refresh to inspect");
    else
        emit changed();
}
void Cad::resume() {
    if (!path.isEmpty() && !current && !staging && !conflict)
        run("refresh");
}
void Cad::unlink() {
    stop();
    if (!watcher.files().isEmpty())
        watcher.removePaths(watcher.files());
    journal.unlink();
    path.clear();
    reviewed.clear();
    base = {};
    remote = {};
    diff = {};
    shapes.clear();
    changedParts.clear();
    shown = -1;
    revision = 0;
    live = conflict = relinking = false;
    report("Model unlinked. The FreeCAD file is unchanged.");
    emit rendered();
}
QString Grid::inspectionTitle() const {
    return book.project.inspection ? q(book.project.inspection->title) : QString{};
}
Cad::Cad(Grid* g) : QObject(g), grid(g) {
    deadline.setSingleShot(true);
    debounce.setSingleShot(true);
    connect(&debounce, &QTimer::timeout, this, [this] { run("push"); });
    connect(&deadline, &QTimer::timeout, this, [this] {
        stop();
        live = false;
        report("FreeCAD timed out. Preview stale.");
    });
    connect(grid, &Grid::edited, this, &Cad::stale);
    connect(grid, &Grid::tabChanged, this, &Cad::changed);
    connect(&watcher, &QFileSystemWatcher::fileChanged, this, [this] {
        if (path.isEmpty() || digest(readFile(path)) == reviewed)
            return;
        stop();
        reviewed.clear();
        live = false;
        report("File moved or edited outside ThickMarks. Preview stale. Refresh or link again.");
    });
    connect(&worker, &QProcess::finished, this, &Cad::finish);
    connect(&worker, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            deadline.stop();
            staging.reset();
            report(worker.errorString() + " · stale");
        }
    });
}
void Cad::stop() {
    debounce.stop();
    deadline.stop();
    action.clear();
    if (worker.state() != QProcess::NotRunning) {
        worker.kill();
        worker.waitForFinished(2000);
    }
    staging.reset();
}
void Cad::reset() {
    stop();
    if (!watcher.files().isEmpty())
        watcher.removePaths(watcher.files());
    path.clear();
    journal = {};
    relinking = false;
    status.clear();
    reviewed.clear();
    base = {};
    diff = {};
    remote = {};
    revision = 0;
    shown = -1;
    current = live = conflict = false;
    shapes.clear();
    changedParts.clear();
    emit rendered();
    emit detached();
    emit changed();
}
void Cad::report(QString text, bool upToDate) {
    current = upToDate;
    status = text;
    emit changed();
}
void Cad::cancel() {
    stop();
    live = false;
    report("Cancelled · preview stale");
}
void Cad::automatic(bool on) {
    live = on && !path.isEmpty() && !base.isEmpty() && !conflict;
    if (!live)
        debounce.stop();
    emit changed();
}
void Cad::stale() {
    if (!grid->book.project.inspection) {
        reset();
        return;
    }
    if (current && !base.isEmpty() && !staging && !debounce.isActive() && !reviewed.isEmpty() &&
        shown == revision && diff.isEmpty()) {
        bool same = true;
        for (auto& [name, f] : grid->book.project.inspection->fields) {
            auto cell = resolve(name);
            if (!cell) {
                same = false;
                break;
            }
            auto value = grid->book.value(*cell);
            if (value.type != Value::Numeric || value.number.dim != Dimension{1} ||
                std::abs(value.number.in("mm").decimal().convert_to<double>() -
                         base[q(name)].toDouble()) > 1e-7) {
                same = false;
                break;
            }
        }
        if (same) {
            emit changed();
            return;
        }
    }
    stop();
    ++revision;
    conflict = false;
    diff = {};
    remote = {};
    if (live && !path.isEmpty())
        debounce.start(550);
    report(live ? "Update pending · preview stale" : "Sheet edited · preview stale");
}
std::optional<Cell> Cad::resolve(const std::string& key, bool part) const {
    auto& v = grid->book.project.inspection;
    if (!v || (part ? !v->parts.contains(key) : !v->fields.contains(key)))
        return {};
    auto& sheet = part ? v->parts.at(key).sheet : v->fields.at(key).sheet;
    auto& target = part ? v->parts.at(key).row : v->fields.at(key).cell;
    for (auto& d : grid->book.project.documents)
        if (d.sheet && d.info.id == sheet)
            for (auto& [label, id] : part ? d.meta.rowIds : d.meta.identities)
                if (id == target)
                    return Cell{sheet, address(label)->pos};
    return {};
}
QVariantMap Cad::state() const {
    QVariantMap fields, parts;
    QStringList delta;
    auto& v = grid->book.project.inspection;
    if (!v)
        return {};
    auto description = [&](const Cell& cell) {
        return q(grid->book.doc(cell.sheet).info.name + "." + label(cell.pos));
    };
    for (auto& [alias, field] : v->fields) {
        auto name = q(alias);
        QVariantMap data;
        if (auto c = resolve(alias)) {
            auto source = q(grid->book.source(*c));
            data = {{"ref", description(*c)},
                    {"source", source},
                    {"result", q(grid->book.display(*c))},
                    {"pull", field.input && !source.startsWith('=') && diff.contains(name) &&
                                 remote.contains(name) && !reviewed.isEmpty()}};
            if (diff.contains(name))
                delta << name + " · " + diff[name].toString() + " · sheet " +
                             q(grid->book.display(*c)) + " / CAD " +
                             QString::number(remote[name].toDouble(), 'g', 12) + " mm";
        }
        fields[name] = data;
    }
    for (auto& [name, p] : v->parts) {
        auto c = resolve(name, true);
        parts[q(name)] =
            QVariantMap{{"color", q(p.color)}, {"ref", c ? description(*c) : "Unbound"}};
    }
    return {{"fields", fields},
            {"parts", parts},
            {"axis", q(v->axis)},
            {"zoom", v->zoom},
            {"focus", q(v->focus)},
            {"status", status},
            {"syncWarning", journal.message()},
            {"history", journal.history().toVariantList()},
            {"syncRevision", journal.revision()},
            {"path", path},
            {"revision", revision},
            {"shown", shown},
            {"current", current},
            {"live", live},
            {"busy", bool(staging)},
            {"diff", delta.join("\n")},
            {"conflict", conflict},
            {"changedParts", changedParts},
            {"canLive", !base.isEmpty() && !conflict}};
}
void Cad::configure() {
    if (!grid->isProject() || grid->book.project.inspection)
        return;
    grid->guarded([&] {
        const auto spec = QJsonDocument::fromJson(readFile(":/cad/pullout.json")).object();
        Inspection view{spec["title"].toString().toStdString(),
                        spec["axis"].toString().toStdString(),
                        spec["focus"].toString().toStdString(),
                        spec["model"].toString().toStdString(),
                        spec["fraction"].toDouble(),
                        spec["zoom"].toDouble()};
        for (auto name : spec["inputs"].toArray())
            view.fields[name.toString().toStdString()].input = true;
        for (auto name : spec["outputs"].toArray())
            view.fields[name.toString().toStdString()].input = false;
        if (view.fields.empty())
            throw std::runtime_error("Missing model definition");
        for (auto& [key, field] : view.fields) {
            for (auto& d : grid->book.project.documents)
                if (d.sheet)
                    if (auto pos = d.lookup(key)) {
                        if (!field.sheet.empty()) {
                            field.sheet.clear();
                            field.cell.clear();
                            break;
                        }
                        field.sheet = d.info.id;
                        field.cell = d.meta.identities.at(label(*pos));
                    }
        }
        auto parts = spec["parts"].toObject();
        for (auto it = parts.begin(); it != parts.end(); ++it)
            view.parts[it.key().toStdString()].color = it.value().toString().toStdString();
        grid->structural([&] { grid->book.project.inspection = view; });
    });
}
void Cad::bind(QString name, bool part) {
    if (!grid->isSheet() || !grid->book.project.inspection)
        return;
    grid->guarded([&] {
        auto c = grid->cell(grid->cursor);
        auto& d = grid->active();
        auto& v = *grid->book.project.inspection;
        auto key = name.toStdString();
        grid->structural([&] {
            if (part) {
                auto& p = v.parts.at(key);
                p.sheet = c.sheet;
                if (!d.meta.rowIds.contains(label({c.pos.row, 0})))
                    throw std::invalid_argument("Select a mapped cut-list row first.");
                p.row = d.meta.rowIds.at(label({c.pos.row, 0}));
            } else {
                auto& id = d.meta.identities[label(c.pos)];
                if (id.empty())
                    id = newId();
                auto& field = v.fields.at(key);
                field.sheet = c.sheet;
                field.cell = id;
            }
        });
    });
}
void Cad::locate(QString name, bool part) {
    if (auto c = resolve(name.toStdString(), part)) {
        auto& tabs = grid->book.project.tabs;
        for (int i = 0; i < int(tabs.size()); ++i)
            if (std::ranges::find(tabs[i], c->sheet) != tabs[i].end()) {
                grid->activate(i);
                grid->go(q(label(c->pos)));
                return;
            }
    }
}
void Cad::edit(QString name, QString text) {
    auto key = name.toStdString();
    if (auto c = resolve(key)) {
        if (grid->active().info.id != c->sheet)
            locate(name, false);
        grid->guarded([&] { grid->apply({grid->book.input(*c, text.toStdString())}); });
    }
}
void Cad::link(QUrl url, bool create) {
    auto file = url.toLocalFile();
    if (!file.endsWith(".FCStd", Qt::CaseInsensitive) || (create && QFile::exists(file))) {
        report("Choose a separate FreeCAD file (.FCStd).");
        return;
    }
    stop();
    live = false;
    reviewed.clear();
    base = journal.baseline();
    relinking = true;
    conflict = false;
    diff = {};
    remote = {};
    shapes.clear();
    shown = -1;
    emit rendered();
    if (!watcher.files().isEmpty())
        watcher.removePaths(watcher.files());
    path = QFileInfo(file).absoluteFilePath();
    run(create ? "create" : "refresh");
}
void Cad::run(QString operation) {
    stop();
    if (!grid->book.project.inspection || path.isEmpty())
        return;
    auto& view = *grid->book.project.inspection;
    auto exe = python();
    if (exe.isEmpty() || !QFileInfo(exe).isExecutable()) {
        report("FreeCAD unavailable. Set THICKMARKS_FREECAD_PYTHON to its Python executable. "
               "Preview stale.");
        return;
    }
    bool create = operation == "create";
    if (relinking && operation != "refresh" && !create) {
        report("Refresh this model before pushing changes.");
        return;
    }
    if (operation != "create" && operation != "refresh" && operation != "push" &&
        operation != "force")
        return;
    auto original = create ? QByteArray() : readFile(path);
    if (!create && original.isEmpty()) {
        report("Missing or unreadable model. Link again · preview stale");
        return;
    }
    before = digest(original);
    if (operation == "force" && (!conflict || reviewed != before)) {
        report("Model changed. Refresh before replacing values.");
        return;
    }
    diff = {};
    remote = {};
    conflict = false;
    QJsonObject values;
    for (auto& [name, f] : view.fields) {
        auto c = resolve(name);
        if (!c) {
            report("Bind " + q(name) + " to a sheet cell · stale");
            return;
        }
        auto value = grid->book.value(*c);
        if (value.type != Value::Numeric || value.number.dim != Dimension{1}) {
            report(q(name + " · " + grid->book.doc(c->sheet).info.name + "." + label(c->pos)) +
                   " requires a length. Use Go to cell · stale");
            return;
        }
        values[q(name)] = value.number.in("mm").decimal().convert_to<double>();
    }
    QStringList parts;
    for (auto& [name, p] : view.parts)
        parts << q(name);
    auto request = QJsonDocument(QJsonObject{{"model", q(view.model)},
                                             {"action", operation},
                                             {"documentId", journal.documentId()},
                                             {"relink", relinking},
                                             {"values", values},
                                             {"base", base},
                                             {"objects", QJsonArray::fromStringList(parts)},
                                             {"fraction", view.fraction}})
                       .toJson();
    auto dir = std::make_unique<QTemporaryDir>();
    auto put = [&](QString name, const QByteArray& data) {
        QFile file(dir->filePath(name));
        return !data.isEmpty() && file.open(QIODevice::WriteOnly) &&
               file.write(data) == data.size() && file.flush();
    };
    if (!dir->isValid() || (!create && !put("source.FCStd", original)) ||
        !put("request.json", request) || !put("adapter.py", readFile(":/cad/adapter.py")) ||
        !put("pullout.py", readFile(":/cad/pullout.py"))) {
        report("Could not stage a copy · preview stale");
        return;
    }
    staging = std::move(dir);
    action = operation;
    deadline.start(30000);
    report("FreeCAD pending · previous preview stale");
    worker.setWorkingDirectory(staging->path());
    worker.start(exe, {"-I", staging->filePath("adapter.py")});
}
void Cad::finish() {
    deadline.stop();
    auto dir = std::move(staging);
    if (action.isEmpty() || !dir)
        return;
    auto result = QJsonDocument::fromJson(readFile(dir->filePath("reply.json"))).object();
    if (worker.exitCode() != 0 || result.isEmpty() || result.contains("error")) {
        live = false;
        report(
            "FreeCAD failed · stale · " +
            result["error"].toString(QString::fromUtf8(worker.readAllStandardError()).right(300)));
        return;
    }
    bool create = action == "create";
    if (create ? QFile::exists(path) : digest(readFile(path)) != before) {
        live = false;
        report("Model changed during recompute. Refresh · stale");
        return;
    }
    reviewed = before;
    remote = result["remote"].toObject();
    diff = result["diff"].toObject();
    conflict = result["conflict"].toBool();
    if (conflict) {
        live = false;
        report("Conflicting changes · stale · choose which values to keep");
        return;
    }
    if (action != "refresh") {
        auto bytes = readFile(dir->filePath("result.FCStd"));
        QSaveFile file(path);
        if (bytes.isEmpty() || !file.open(QIODevice::WriteOnly) ||
            file.write(bytes) != bytes.size() || !file.commit()) {
            report("Could not save the model · stale");
            return;
        }
        reviewed = digest(bytes);
    }
    const auto uid = result["documentId"].toString();
    journal.associate(path, uid, !diff.isEmpty() && relinking);
    relinking = false;
    base = journal.baseline();
    if (!watcher.files().contains(path))
        watcher.addPath(path);
    if (!diff.isEmpty()) {
        live = false;
        report("CAD and sheet differ · preview stale");
        return;
    }
    journal.synchronized(action, remote, reviewed);
    revision = std::max(revision, journal.revision());
    base = remote;
    auto next = result["shapes"].toObject().toVariantMap();
    changedParts.clear();
    for (auto it = next.begin(); it != next.end(); ++it)
        if (shapes.contains(it.key()) && shapes[it.key()] != it.value())
            changedParts << it.key();
    shapes = next;
    shown = revision;
    report("Recomputed · revision " + QString::number(shown), true);
    emit rendered();
}
void Cad::pull(QString name) {
    auto key = name.toStdString();
    auto c = resolve(key);
    if (!c || !diff.contains(name) || !remote.contains(name) ||
        !grid->book.project.inspection->fields.at(key).input ||
        grid->book.source(*c).starts_with('=') || digest(readFile(path)) != reviewed) {
        report("Refresh and choose an editable input. Formulas are preserved.");
        return;
    }
    live = false;
    auto from = grid->book.value(*c).number.in("mm").decimal().convert_to<double>();
    auto to = remote[name].toDouble();
    auto input = QString::number(to, 'f', 10) + " mm";
    edit(name, input);
    if (grid->book.source(*c) == input.toStdString()) {
        journal.imported(name, from, to);
        emit changed();
    }
}
} // namespace thickmarks
