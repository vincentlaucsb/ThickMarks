#pragma once
#include "grid.hpp"
#include <QLockFile>
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <expected>
#include <functional>
namespace thickmarks {
class Documents : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject* grid READ model CONSTANT)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QStringList recent READ recent NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool named READ named NOTIFY changed)
    Q_PROPERTY(bool quickPad READ quickPad NOTIFY changed)
    Q_PROPERTY(bool autoSave READ autoSave WRITE setAutoSave NOTIFY changed)
  public:
    Grid grid;
    QObject* model() {
        return &grid;
    }
    Q_INVOKABLE void exportSheet(QUrl);
    Q_INVOKABLE void projectCopy(QUrl);
    Q_INVOKABLE void openTable(QUrl, QString separator, QString quote);
    explicit Documents(QString directory = {});
    static constexpr qsizetype maxBytes = 4 * 1024 * 1024;
    static std::expected<QByteArray, QString> validate(QByteArray utf8);
    QString name() const;
    QStringList recent() const;
    bool dirty() const {
        return recovered || modified || (!grid.isProject() && text != saved);
    }
    bool named() const {
        return !file.isEmpty() && (!grid.isProject() || archiveFile);
    }
    Q_INVOKABLE QString start(QString path);
    Q_INVOKABLE void openQuickPad();
    bool quickPad() const {
        return padLock.isLocked() && !grid.isProject();
    }
    bool autoSave() const {
        return automatic;
    }
    void setAutoSave(bool enabled);
    Q_INVOKABLE bool flushAutomatic();
    Q_INVOKABLE void restore();
    Q_INVOKABLE void modify(QString source);
    Q_INVOKABLE void create();
    Q_INVOKABLE void open(QUrl);
    Q_INVOKABLE void fromTemplate(QUrl source);
    Q_INVOKABLE void saveTemplate(QUrl destination);
    Q_INVOKABLE void openRecent(QString path) {
        open(QUrl::fromLocalFile(path));
    }
    QString projectPath() const {
        return archiveFile && grid.isProject() ? file : QString{};
    }
    QByteArray projectRevision() const {
        return projectPath().isEmpty() ? QByteArray{} : diskHash;
    }
    // Return true after committing the exact bytes, false to use the default writer.
    // Throw to abort the save without clearing dirty state.
    std::function<bool(const QString&, const QByteArray&)> projectWriter;
    Q_INVOKABLE bool save(QUrl url);
    Q_INVOKABLE void discard();
    Q_INVOKABLE void recover();
    bool writeExport(QUrl url, const QByteArray& data);
  signals:
    void loaded(QString source);
    void changed();
    void failed(QString message);

  private:
    bool write(QString path, const QByteArray&);
    void remember();
    QString templateSource, file, text, saved, backup, localPad;
    QByteArray diskHash;
    bool automatic = false;
    void releasePad();
    bool reserved(const QString& path) const;
    bool recovered = false, modified = false, archiveFile = false;
    void install(Project, bool native, QString path, bool recovery = false);
    QByteArray encode(bool recovery = false);
    QTimer debounce;
    QLockFile lock, padLock;
    QSettings prefs;
};
} // namespace thickmarks
