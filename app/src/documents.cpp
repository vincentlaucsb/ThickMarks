#include "documents.hpp"
#include <QCryptographicHash>
#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringDecoder>
#include <thickmarks/views.hpp>
namespace thickmarks {
namespace {
bool sameFile(const QString& a, const QString& b) {
    // Two nonexistent paths can both have an empty canonical file name.
    const QFileInfo first(a), second(b);
    if (first.exists() && second.exists())
        return first == second;
    return QDir::cleanPath(first.absoluteFilePath())
               .compare(QDir::cleanPath(second.absoluteFilePath()),
#ifdef Q_OS_WIN
                        Qt::CaseInsensitive
#else
                        Qt::CaseSensitive
#endif
                        ) == 0;
}
QByteArray fingerprint(const QByteArray& bytes) {
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}
QString directoryPath(QString directory) {
    if (directory.isEmpty())
        directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(directory);
    return directory + "/";
}
} // namespace
Documents::Documents(QString directory)
    : backup(directoryPath(directory) + "recovery.thickmarks"),
      localPad(directoryPath(directory) + "QuickPad.thickscratch"), lock(backup + ".lock"),
      padLock(localPad + ".lock"),
      prefs(directoryPath(directory) + "preferences.ini", QSettings::IniFormat) {
    connect(&grid, &Grid::failed, this, &Documents::failed);
    connect(&grid, &Grid::edited, this, [this] {
        modified = true;
        debounce.start();
        emit changed();
    });
    connect(&grid, &Grid::tabChanged, this, [this] {
        if (grid.isProject())
            releasePad();
        auto* pad = grid.padDocument();
        text = pad ? QString::fromStdString(pad->text) : QString{};
        emit loaded(text);
        emit changed();
    });
    lock.setStaleLockTime(0);
    lock.tryLock();
    debounce.setSingleShot(true);
    debounce.setInterval(650);
    padLock.setStaleLockTime(0);
    connect(&debounce, &QTimer::timeout, this, [this] {
        if (!flushAutomatic() || dirty())
            recover();
    });
}
QString Documents::name() const {
    if (quickPad())
        return "Quick scratchpad";
    return file.isEmpty() ? (recovered ? "Recovered" : "Untitled") : QFileInfo(file).fileName();
}
QStringList Documents::recent() const {
    return prefs.value("recent").toStringList();
}
void Documents::remember() {
    auto list = recent();
    list.removeAll(file);
    list.prepend(file);
    prefs.setValue("recent", list.mid(0, 8));
}
QString Documents::start(QString path) {
    // An explicit launch must never consume or discard another session's backup.
    if (!path.isEmpty()) {
        bool pending = lock.isLocked() && QFile::exists(backup);
        if (pending)
            lock.unlock();
        open(QUrl::fromLocalFile(path));
        if (pending)
            return "Recovery is waiting. Launch ThickMarks separately to restore it. Save this "
                   "window manually.";
    } else if (lock.isLocked() && QFile::exists(backup)) {
        restore();
        if (!lock.isLocked())
            return "Recovery failed. The original copy is preserved. Save this window manually.";
    } else {
        openQuickPad();
    }
    return lock.isLocked()
               ? QString{}
               : QStringLiteral("Another window owns recovery. Save project edits manually.");
}
bool Documents::reserved(const QString& path) const {
    return sameFile(path, backup) || sameFile(path, localPad);
}
void Documents::releasePad() {
    if (padLock.isLocked())
        padLock.unlock();
}
void Documents::openQuickPad() {
    if (quickPad())
        return;
    if (!padLock.tryLock()) {
        emit failed(
            "Quick scratchpad is in use. Switch to its window or use a new scratchpad here.");
        return;
    }
    try {
        QFile f(localPad);
        QByteArray bytes;
        if (f.exists()) {
            if (!f.open(QIODevice::ReadOnly))
                throw std::runtime_error("Cannot read the quick scratchpad.");
            bytes = f.read(maxBytes + 1);
            if (f.error() != QFile::NoError)
                throw std::runtime_error("Could not read the quick scratchpad.");
        }
        auto valid = validate(bytes);
        if (!valid)
            throw std::runtime_error(valid.error().toStdString());
        checkText(valid->toStdString());
        Project p;
        p.add("Scratchpad", false, valid->toStdString());
        install(std::move(p), false, {});
    } catch (const std::exception& e) {
        releasePad();
        emit failed(QString::fromUtf8(e.what()));
    }
}
void Documents::setAutoSave(bool enabled) {
    if (!named() || !grid.isProject() || enabled == automatic)
        return;
    automatic = enabled;
    if (dirty())
        debounce.start();
    emit changed();
}
bool Documents::flushAutomatic() {
    if (!dirty())
        return true;
    if (quickPad()) {
        auto valid = validate(text.toUtf8());
        if (!valid || !write(localPad, *valid)) {
            // Allow Save As or explicit discard if local storage becomes unavailable.
            releasePad();
            emit changed();
            if (!valid)
                emit failed(valid.error());
            return false;
        }
        saved = text;
        discard();
        emit changed();
    } else if (automatic) {
        QFile prior(file);
        bool same = prior.open(QIODevice::ReadOnly) && prior.size() <= qint64(maxProjectBytes) &&
                    fingerprint(prior.read(maxProjectBytes + 1)) == diskHash &&
                    prior.error() == QFile::NoError;
        prior.close();
        if (!same || !save({})) {
            setAutoSave(false);
            if (!same)
                emit failed("Autosave stopped. The project changed on disk or is unavailable. Use "
                            "Save As to keep your edits separately.");
            return false;
        }
    }
    return true;
}
void Documents::restore() {
    if (!lock.isLocked()) {
        emit failed("Recovery is in use by another window. Save your work manually.");
        return;
    }
    QFile f(backup);
    if (!f.exists())
        return;
    try {
        if (!f.open(QIODevice::ReadOnly))
            throw std::runtime_error(f.errorString().toStdString());
        auto bytes = f.read(maxProjectBytes + 1);
        if (f.error() != QFile::NoError || !f.atEnd() || bytes.size() > qint64(maxProjectBytes))
            throw std::runtime_error("Cannot read recovery file");
        install(Project::read(bytes.toStdString()), bytes.startsWith("PK\003\004"), {}, true);
    } catch (const std::exception& e) {
        // An unreadable or newer recovery file must survive subsequent edits, Open and Save.
        lock.unlock();
        emit failed(QStringLiteral("Could not restore %1. %2")
                        .arg(QDir::toNativeSeparators(backup), QString::fromUtf8(e.what())));
    }
}
void Documents::modify(QString source) {
    if (!grid.hasPad() || text == source)
        return;
    bool before = dirty();
    if (grid.isProject())
        modified = true;
    grid.padDocument()->text = source.toStdString();
    text = std::move(source);
    if (dirty())
        debounce.start();
    else if (before)
        discard();
    if (before != dirty())
        emit changed();
}
void Documents::discard() {
    debounce.stop();
    if (lock.isLocked())
        QFile::remove(backup);
}
void Documents::recover() {
    if (!dirty()) {
        discard();
        return;
    }
    if (lock.isLocked())
        try {
            write(backup, encode(true));
        } catch (const std::exception& e) {
            emit failed(e.what());
        }
}
void Documents::create() {
    releasePad();
    Project p;
    p.add("Scratchpad");
    install(std::move(p), false, {});
}
std::expected<QByteArray, QString> Documents::validate(QByteArray utf8) {
    if (utf8.size() > maxBytes)
        return std::unexpected(
            QStringLiteral("Reduce the scratchpad to 4 MiB of UTF-8 text or less."));
    if (utf8.contains('\0'))
        return std::unexpected(
            QStringLiteral("Remove embedded null characters from the scratchpad."));
    if (utf8.contains('\r'))
        utf8.replace("\r\n", "\n").replace('\r', '\n');
    if (utf8.count('\n') >= 10000)
        return std::unexpected(QStringLiteral("Reduce the scratchpad to at most 10,000 lines."));
    return utf8;
}
void Documents::install(Project p, bool native, QString path, bool recovery) {
    for (auto& d : p.documents)
        if (!d.sheet && !d.sketch && !recovery) {
            auto bytes = validate(QByteArray::fromStdString(d.text));
            if (!bytes)
                throw std::runtime_error(bytes.error().toStdString());
            d.text = bytes->toStdString();
        }
    saved = recovery ? QString() : QString::fromStdString(p.documents.front().text);
    automatic = false;
    templateSource.clear();
    file = path;
    recovered = recovery;
    modified = false;
    archiveFile = native;
    if (!path.isEmpty() || native || recovery)
        releasePad();
    grid.load(std::move(p), native);
    if (native && !path.isEmpty())
        grid.projectFile(path, false);
    if (!recovery)
        discard();
    if (!file.isEmpty())
        remember();
    emit changed();
}
namespace {
Project freshPlan(std::string bytes) {
    if (!bytes.starts_with("PK\003\004"))
        throw std::runtime_error("Choose a native project template.");
    Book b(Project::read(bytes));
    b.project.id = newId();
    for (auto& d : b.project.documents) {
        d.meta.history.clear();
        if (!d.sheet)
            continue;
        for (int r = 0; r < d.sheet->rows(); ++r)
            for (int c = 0; c < d.sheet->cols(); ++c) {
                Cell key{d.info.id, {r, c}};
                if (auto counter = CounterField::read(d.sheet->raw(key.pos))) {
                    counter->current = 0;
                    d.sheet->set(key.pos, counter->encode());
                }
            }
        for (auto& view : d.meta.views) {
            Projection v(b, d, view);
            for (auto& row : v.order) {
                auto cell = v.target(row, "completed");
                auto raw = b.source(cell);
                if (raw.starts_with('=') || CounterField::read(raw))
                    continue;
                d.sheet->set(cell.pos, b.value(cell).type == Value::Boolean ? "FALSE" : "0");
            }
        }
    }
    return std::move(b.project);
}
} // namespace
void Documents::fromTemplate(QUrl source) {
    QString path = source.scheme() == "qrc" ? ":" + source.path() : source.toLocalFile();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > qint64(maxProjectBytes)) {
        emit failed("Cannot read template. Choose a local project up to 128 MiB.");
        return;
    }
    try {
        install(freshPlan(f.readAll().toStdString()), true, {});
        templateSource = path;
    } catch (const std::exception& e) {
        emit failed(QString::fromUtf8(e.what()));
    }
}
void Documents::saveTemplate(QUrl destination) {
    auto path = destination.toLocalFile();
    if (!grid.isProject() || QFile::exists(path) || reserved(path) ||
        !path.endsWith(".thickmarks", Qt::CaseInsensitive)) {
        emit failed("Choose a new .thickmarks file for the template.");
        return;
    }
    try {
        write(path, QByteArray::fromStdString(freshPlan(encode().toStdString()).archive()));
    } catch (const std::exception& e) {
        emit failed(QString::fromUtf8(e.what()));
    }
}
void Documents::open(QUrl url) {
    openTable(url, {}, "\"");
}
void Documents::openTable(QUrl url, QString separator, QString quote) {
    auto path = url.toLocalFile();
    if (reserved(path)) {
        emit failed("Choose a document outside the automatic storage files.");
        return;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        emit failed(f.errorString());
        return;
    }
    try {
        auto ext = QFileInfo(path).suffix().toLower();
        bool table = !separator.isEmpty() || ext == "csv" || ext == "tsv";
        bool zip = f.peek(4).startsWith("PK\003\004") || f.peek(4).startsWith("PK\005\006");
        if (f.size() > qint64(maxProjectBytes))
            throw std::runtime_error("File exceeds 128 MiB");
        auto bytes = f.readAll();
        if (f.error() != QFile::NoError)
            throw std::runtime_error(f.errorString().toStdString());
        if (zip) {
            auto project = Project::read(bytes.toStdString());
            diskHash = fingerprint(bytes);
            install(std::move(project), true, path);
            return;
        }
        if (table) {
            Project p;
            if (separator.isEmpty())
                separator = ext == "tsv" ? "\t" : ",";
            auto& d =
                p.add(QFileInfo(path).completeBaseName().replace("#", "_").toStdString(), true,
                      bytes.toStdString(), {separator.toStdString(), quote.toStdString()});
            d.info.formulas = false;
            install(std::move(p), false, path);
            return;
        }
        auto valid = validate(bytes);
        if (!valid) {
            emit failed(valid.error());
            return;
        }
        QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
        QString source = decoder(*valid);
        if (decoder.hasError())
            throw std::runtime_error("Choose a UTF-8 text file.");
        install(Project::read(source.toStdString()), false, path);
    } catch (const std::exception& e) {
        emit failed(QString::fromUtf8(e.what()));
    }
}
QByteArray Documents::encode(bool recovery) {
    if (!recovery)
        for (auto& d : grid.book.project.documents)
            if (!d.sheet && !d.sketch) {
                auto checked = validate(QByteArray::fromStdString(d.text));
                if (!checked)
                    throw std::runtime_error(checked.error().toStdString());
            }
    if (grid.isProject() || (grid.isSheet() && recovery))
        return QByteArray::fromStdString(grid.book.project.archive());
    if (grid.isSheet())
        return QByteArray::fromStdString(grid.active().sheet->csv());
    return text.toUtf8();
}
void Documents::projectCopy(QUrl url) {
    if (url.isEmpty())
        return;
    if (quickPad() && !flushAutomatic())
        return;
    grid.promote();
    if (!save(url)) {
        modified = true;
        emit changed();
    }
}
void Documents::exportSheet(QUrl url) {
    auto path = url.toLocalFile();
    if (!grid.isSheet() || sameFile(path, file) || sameFile(path, backup) ||
        !path.endsWith(".csv", Qt::CaseInsensitive)) {
        emit failed("Choose a separate CSV file.");
        return;
    }
    try {
        write(path, QByteArray::fromStdString(grid.evaluatedCsv()));
    } catch (const std::exception& e) {
        emit failed(e.what());
    }
}
bool Documents::write(QString path, const QByteArray& bytes) {
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit()) {
        emit failed(f.errorString());
        return false;
    }
    return true;
}
bool Documents::save(QUrl url) {
    QString path = url.isEmpty() ? file : url.toLocalFile();
    if (reserved(path)) {
        emit failed("This path is reserved for automatic storage.");
        return false;
    }
    if (path.isEmpty())
        return false;
    if (quickPad() && !flushAutomatic())
        return false;
    if (grid.isProject()) {
        if (!path.endsWith(".thickmarks", Qt::CaseInsensitive) ||
            (!archiveFile && !file.isEmpty() && sameFile(path, file)) ||
            (!templateSource.isEmpty() && sameFile(path, templateSource))) {
            emit failed("Save As a separate .thickmarks project to keep the original.");
            return false;
        }
        if (QFile::exists(path)) {
            QFile prior(path);
            if (!prior.open(QIODevice::ReadOnly) || prior.read(4) != "PK\003\004") {
                emit failed("Choose a new name to preserve this text file.");
                return false;
            }
        }
    } else if (grid.isSheet() && !path.endsWith(".csv", Qt::CaseInsensitive) &&
               !path.endsWith(".tsv", Qt::CaseInsensitive)) {
        emit failed("Choose CSV or TSV, or Save As Project.");
        return false;
    } else if (!grid.isSheet() && QFile::exists(path)) {
        QFile prior(path);
        if (!prior.open(QIODevice::ReadOnly) || prior.read(4) == "PK\003\004") {
            emit failed("Choose a new name to preserve the archive.");
            return false;
        }
    }
    try {
        auto bytes = encode();
        bool handled = grid.isProject() && projectWriter && projectWriter(path, bytes);
        if (!handled && !write(path, bytes))
            return false;
        if (grid.isProject())
            diskHash = fingerprint(bytes);
    } catch (const std::exception& e) {
        emit failed(QString::fromUtf8(e.what()));
        return false;
    }
    modified = false;
    if (path != file)
        automatic = false;
    releasePad();
    archiveFile = grid.isProject();
    file = path;
    if (archiveFile)
        grid.projectFile(path, true);
    saved = text;
    recovered = false;
    discard();
    remember();
    emit changed();
    return true;
}
bool Documents::writeExport(QUrl url, const QByteArray& data) {
    auto path = url.toLocalFile();
    if (!path.endsWith(".md", Qt::CaseInsensitive) || (!file.isEmpty() && sameFile(path, file))) {
        emit failed("Choose a separate .md file.");
        return false;
    }
    return write(path, data);
}
} // namespace thickmarks
