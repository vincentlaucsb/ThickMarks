#pragma once
#include "cadsync.hpp"
#include "grid.hpp"
#include <QFileSystemWatcher>
#include <QImage>
#include <QJsonObject>
#include <QProcess>
#include <QQuickPaintedItem>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>

namespace thickmarks {
// Keep projected coordinates and hit testing in the same pixel space.
class OrbitSurface : public QQuickPaintedItem {
    Q_OBJECT
  public:
    using QQuickPaintedItem::QQuickPaintedItem;
    Q_INVOKABLE void renderMesh(QVariantList faces, bool transparent);
    Q_INVOKABLE QString pick(int x, int y) const;
    void paint(QPainter*) override;

  private:
    QImage image;
    QVector<int> ids;
    QStringList names;
};
class Cad : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(QVariantMap geometry READ geometry NOTIFY rendered)
  public:
    explicit Cad(Grid*);
    ~Cad() override {
        stop();
    }
    Q_INVOKABLE QObject* surface(QQuickItem* parent) {
        return new OrbitSurface(parent);
    }
    void reset();
    void projectFile(QString path, bool saving);
    Q_INVOKABLE void resume();
    Q_INVOKABLE void unlink();
    QVariantMap state() const;
    QVariantMap geometry() const {
        return shapes;
    }
    Q_INVOKABLE void configure();
    Q_INVOKABLE void bind(QString name, bool part);
    Q_INVOKABLE void locate(QString name, bool part);
    Q_INVOKABLE void edit(QString name, QString text);
    Q_INVOKABLE void link(QUrl file, bool create);
    Q_INVOKABLE void run(QString action);
    Q_INVOKABLE void pull(QString name);
    Q_INVOKABLE void automatic(bool on);
    Q_INVOKABLE void cancel();
  signals:
    void changed();
    void rendered();
    void detached();

  private:
    Grid* grid;
    CadSync journal;
    bool relinking = false;
    std::optional<Cell> resolve(const std::string&, bool part = false) const;
    void stop();
    void stale();
    void finish();
    void report(QString text, bool upToDate = false);
    QString path, status, action;
    QVariantMap shapes;
    QStringList changedParts;
    QJsonObject remote, diff, base;
    QByteArray before, reviewed;
    bool current = false, live = false, conflict = false;
    int revision = 0, shown = -1;
    QProcess worker;
    QTimer debounce, deadline;
    QFileSystemWatcher watcher;
    std::unique_ptr<QTemporaryDir> staging;
};
} // namespace thickmarks
