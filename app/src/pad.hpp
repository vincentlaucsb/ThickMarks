#pragma once
#include "documents.hpp"
#include "shortcuts.hpp"
#include <QObject>
#include <QQuickTextDocument>
#include <QThread>
#include <QVariant>
#include <atomic>
#include <thickmarks/scratchpad.hpp>
namespace thickmarks {
class Pad : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList rows READ rows NOTIFY updated)
    Q_PROPERTY(QVariantMap detail READ detail NOTIFY detailChanged)
    Q_PROPERTY(QString mono READ mono CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QObject* shortcuts READ shortcuts CONSTANT)
  public:
    explicit Pad(QString directory = {});
    Documents files;
    QObject* shortcuts() {
        return &hotkeys;
    }
    Q_INVOKABLE QVariantList variablesBefore(int position) const;
    Q_INVOKABLE int insertVariable(int start, int end, const QString& name);
    Q_INVOKABLE void exportFile(QUrl url);
    ~Pad() override;
    QVariantList rows() const {
        return displayed;
    }
    QVariantMap detail() const {
        return info;
    }
    bool busy() const {
        return pending;
    }
    QString mono() const;
    Q_INVOKABLE void attach(QQuickTextDocument*, bool dark);
    Q_INVOKABLE int rowAt(int position) const;
    Q_INVOKABLE void edit(QString source);
    Q_INVOKABLE void select(int line);
    Q_INVOKABLE void convert(QString id);
    Q_INVOKABLE void settings(int divisions, int mode);
    Q_INVOKABLE void copy(QString text);
  signals:
    void updated();
    void detailChanged();
    void busyChanged();

  private:
    Shortcuts hotkeys;
    void inspect();
    QThread thread;
    QObject* worker;
    QQuickTextDocument* document = nullptr;
    Scratchpad pad;
    std::atomic<quint64> revision = 0;
    bool pending = false;
    std::vector<Line> lines;
    QVariantList displayed;
    QVariantMap info;
    int active = 0, precision = 16;
    Rounding rounding = Rounding::Nearest;
    std::string selected;
};
} // namespace thickmarks
