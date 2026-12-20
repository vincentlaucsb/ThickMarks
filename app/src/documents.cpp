#include "documents.hpp"
#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringDecoder>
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
QString directoryPath(QString directory) {
    if (directory.isEmpty())
        directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(directory);
    return directory + "/";
}
} // namespace
Documents::Documents(QString directory)
    : backup(directoryPath(directory) + "recovery.thickmarks"), lock(backup + ".lock"),
      prefs(directoryPath(directory) + "preferences.ini", QSettings::IniFormat) {
    lock.setStaleLockTime(0);
    lock.tryLock();
    debounce.setSingleShot(true);
    debounce.setInterval(650);
    connect(&debounce, &QTimer::timeout, this, &Documents::recover);
}
QString Documents::name() const {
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
void Documents::restore() {
    if (!lock.isLocked()) {
        emit failed("Recovery is in use by another window. Save your work manually.");
        return;
    }
    QFile f(backup);
    if (f.exists() && f.open(QIODevice::ReadOnly)) {
        text = QString::fromUtf8(f.readAll());
        recovered = true;
        emit loaded(text);
        emit changed();
    }
}
void Documents::modify(QString source) {
    bool before = dirty();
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
        write(backup, text.toUtf8());
}
void Documents::create() {
    discard();
    file.clear();
    text.clear();
    saved.clear();
    recovered = false;
    emit loaded(text);
    emit changed();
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
void Documents::open(QUrl url) {
    if (sameFile(url.toLocalFile(), backup)) {
        emit failed("Choose a document outside the recovery file.");
        return;
    }
    QFile f(url.toLocalFile());
    if (!f.open(QIODevice::ReadOnly)) {
        emit failed(f.errorString());
        return;
    }
    auto bytes = validate(f.read(maxBytes + 1));
    if (f.error() != QFile::NoError) {
        emit failed(f.errorString());
        return;
    }
    if (!bytes) {
        emit failed(bytes.error());
        return;
    }
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    QString source = decoder(*bytes);
    if (decoder.hasError()) {
        emit failed("Choose a UTF-8 text file.");
        return;
    }
    discard();
    file = f.fileName();
    recovered = false;
    saved = text = source;
    remember();
    emit loaded(text);
    emit changed();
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
    if (sameFile(path, backup)) {
        emit failed("This path is reserved for automatic recovery.");
        return false;
    }
    auto bytes = validate(text.toUtf8());
    if (!bytes) {
        emit failed(bytes.error());
        return false;
    }
    if (path.isEmpty() || !write(path, *bytes))
        return false;
    file = path;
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
