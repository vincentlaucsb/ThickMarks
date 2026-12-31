#include "cadsync.hpp"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <limits>

namespace thickmarks {
namespace {
constexpr qint64 limit = 8 * 1024 * 1024;
QString sidecar(QString project) {
    if (project.isEmpty())
        return {};
    QFileInfo info(project);
    return info.absoluteDir().filePath(info.completeBaseName() + ".sync.json");
}
QString hash(const QByteArray& data) {
    return "sha256:" + QString::fromLatin1(data.toHex());
}
QJsonObject change(double from, double to) {
    return {{"from", from}, {"to", to}};
}
bool valid(const QJsonObject& entry) {
    const auto filename = entry["path"].toString();
    auto rev = entry["revision"].toInt(-1);
    if (!filename.endsWith(".FCStd", Qt::CaseInsensitive) || filename.contains(QChar::Null) ||
        entry["documentId"].toString().isEmpty() || rev < 0 ||
        rev >= std::numeric_limits<int>::max() - 1 || !entry["history"].isArray() ||
        entry["history"].toArray().size() > 100)
        return false;
    if (!entry.contains("lastSync"))
        return true;
    auto last = entry["lastSync"].toObject();
    auto fields = last["values"].toObject();
    if (last["unit"] != "mm" || fields.isEmpty() || fields.size() > 128 ||
        last["revision"].toInt(-1) > rev || last["revision"].toInt() <= 0 ||
        last["modelHash"].toString().size() != 71)
        return false;
    for (auto value : fields)
        if (!value.isDouble())
            return false;
    return true;
}
} // namespace
void CadSync::open(QString project, QString id) {
    *this = {};
    file = sidecar(project);
    projectId = id;
    if (file.isEmpty() || !QFileInfo::exists(file))
        return;
    QFile f(file);
    blocked = true;
    warning = "Could not read sync history. Move the sidecar aside and link again.";
    if (!f.open(QIODevice::ReadOnly) || f.size() > limit || QFileInfo(file).isSymLink())
        return;
    original = f.readAll();
    auto data = QJsonDocument::fromJson(original).object();
    if (data["version"] != 1 || data["projectId"] != id || !data["links"].isArray()) {
        warning = "Ignored invalid or unrelated sync file. Move it aside to save a new link.";
        return;
    }
    QJsonObject found;
    for (auto item : data["links"].toArray()) {
        auto entry = item.toObject();
        if (entry["id"] != "inspection")
            continue;
        if (!found.isEmpty() || !valid(entry))
            return;
        found = entry;
    }
    root = data;
    link = found;
    if (!link.isEmpty())
        path = QDir::cleanPath(
            QFileInfo(file).absoluteDir().absoluteFilePath(link["path"].toString()));
    warning.clear();
    blocked = false;
}
void CadSync::saveAs(QString project, QString id) {
    auto next = sidecar(project);
    if (next == file)
        return;
    // A first save can follow several successful syncs in an untitled project.
    // Other bindings remain relative to their own project on Save As.
    if (!file.isEmpty())
        root = {};
    file = next;
    projectId = id;
    original.clear();
    blocked = false;
    warning.clear();
    if (!link.isEmpty())
        write();
}
void CadSync::write() {
    if (file.isEmpty()) {
        warning = link.isEmpty() ? QString() : "Save the project to remember this link.";
        return;
    }
    if (blocked && QFileInfo::exists(file))
        return;
    if (blocked) {
        blocked = false;
        original.clear();
    }
    auto links = root["links"].toArray();
    for (qsizetype i = 0; i < links.size(); ++i)
        if (links.at(i).toObject()["id"] == "inspection") {
            links.removeAt(i);
            break;
        }
    if (!link.isEmpty()) {
        link["path"] = QFileInfo(file).absoluteDir().relativeFilePath(path);
        links.prepend(link);
    }
    root["version"] = 1;
    root["projectId"] = projectId;
    root["links"] = links;
    auto bytes = QJsonDocument(root).toJson(QJsonDocument::Compact);
    QFile prior(file);
    if (prior.exists() && (QFileInfo(file).isSymLink() || !prior.open(QIODevice::ReadOnly) ||
                           prior.size() > limit || prior.readAll() != original)) {
        warning = "Sync file changed outside ThickMarks. Reopen the project before syncing again.";
        return;
    }
    prior.close();
    QSaveFile out(file);
    if (bytes.size() > limit || !out.open(QIODevice::WriteOnly) ||
        out.write(bytes) != bytes.size() || !out.commit()) {
        warning = "Sync history could not be saved. Check permissions for " + file;
        return;
    }
    original = bytes;
    warning.clear();
}
void CadSync::associate(QString model, QString uid, bool incomplete) {
    if (documentId() != uid) {
        link = {
            {"id", "inspection"}, {"documentId", uid}, {"revision", 0}, {"history", QJsonArray{}}};
    }
    path = model;
    if (incomplete)
        write();
}
void CadSync::append(QString op, QJsonObject changes) {
    QJsonArray events = history();
    link["revision"] = revision() + 1;
    events.append(
        QJsonObject{{"timestamp", QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
                    {"operation", op},
                    {"revision", revision()},
                    {"unit", "mm"},
                    {"changes", changes}});
    while (events.size() > 100)
        events.removeFirst();
    link["history"] = events;
}
void CadSync::synchronized(QString operation, const QJsonObject& values,
                           const QByteArray& fingerprint) {
    auto prior = baseline();
    auto last = link["lastSync"].toObject();
    if (operation == "refresh" && prior == values && last["modelHash"] == hash(fingerprint)) {
        if (link["path"] != QFileInfo(file).absoluteDir().relativeFilePath(path) ||
            !warning.isEmpty())
            write();
        return;
    }
    QJsonObject changes;
    for (auto it = values.begin(); it != values.end(); ++it)
        if (prior.contains(it.key()) && it.value() != prior[it.key()])
            changes[it.key()] = change(prior[it.key()].toDouble(), it.value().toDouble());
    append(operation, changes);
    auto snapshot = QJsonDocument(values).toJson(QJsonDocument::Compact);
    link["lastSync"] = QJsonObject{
        {"revision", revision()},
        {"unit", "mm"},
        {"values", values},
        {"timestamp", history().last().toObject()["timestamp"].toString()},
        {"projectHash", hash(QCryptographicHash::hash(snapshot, QCryptographicHash::Sha256))},
        {"modelHash", hash(fingerprint)}};
    write();
}
void CadSync::imported(QString key, double from, double to) {
    append("import", {{key, change(from, to)}});
    // One input is not a successful synchronization of all derived outputs.
    write();
}
void CadSync::unlink() {
    path.clear();
    link = {};
    write();
}
} // namespace thickmarks
