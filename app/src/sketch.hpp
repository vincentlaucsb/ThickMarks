#pragma once
#include "ink.hpp"
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <memory>

namespace thickmarks {
class Grid;
class SketchBridge final : public QObject {
    Q_OBJECT
  public:
    explicit SketchBridge(Grid*);
    ~SketchBridge() override;
    void reset();
    void attach();
    bool available() const;
    size_t recognitionRequests() const {
        return requests;
    }
    Q_INVOKABLE void ready();
    Q_INVOKABLE void mounted(QString session);
    Q_INVOKABLE bool scene(QString session, QString data);
    Q_INVOKABLE void recognize(QString session, int revision, QString data);
    Q_INVOKABLE void cancel(QString session);
    Q_INVOKABLE void pick(QString session);
    Q_INVOKABLE QVariantMap preview(QString session, QString target, bool create);
    Q_INVOKABLE QString linkCell(QString session, QString request);
    Q_INVOKABLE QString unlink(QString session, QString id);
    void flush(std::function<void()>);
    Q_INVOKABLE void flushed(QString session, int serial, bool ok);
  signals:
    void canvasReady();
    void opened(QString session, QString data);
    void updates(QString data);
    void picked(QString address);
    void showGrid();
    void result(int revision, QString data);
    void requestFlush(int serial);

  private:
    Grid& grid;
    QString token;
    std::string sheet, sketch;
    int flushId = 0;
    size_t requests = 0;
    std::function<void()> pending;
    std::shared_ptr<std::atomic_bool> stop;
    QTimer timer;
    QJsonObject last;
    bool current(const QString&) const;
    void refresh();
};
} // namespace thickmarks
