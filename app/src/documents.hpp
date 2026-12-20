#pragma once
#include <QLockFile>
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <expected>
namespace thickmarks {
class Documents : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QStringList recent READ recent NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool named READ named NOTIFY changed)
  public:
    explicit Documents(QString directory = {});
    static constexpr qsizetype maxBytes = 4 * 1024 * 1024;
    static std::expected<QByteArray, QString> validate(QByteArray utf8);
    QString name() const;
    QStringList recent() const;
    bool dirty() const {
        return recovered || text != saved;
    }
    bool named() const {
        return !file.isEmpty();
    }
    Q_INVOKABLE void restore();
    Q_INVOKABLE void modify(QString source);
    Q_INVOKABLE void create();
    Q_INVOKABLE void open(QUrl);
    Q_INVOKABLE void openRecent(QString path) {
        open(QUrl::fromLocalFile(path));
    }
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
    QString file, text, saved, backup;
    bool recovered = false;
    QTimer debounce;
    QLockFile lock;
    QSettings prefs;
};
} // namespace thickmarks
