#pragma once
#include <QKeySequence>
#include <QObject>
#include <QSettings>
#include <QVariantMap>

namespace thickmarks {
class Shortcuts : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap bindings READ bindings NOTIFY changed)
    Q_PROPERTY(QStringList actions READ actions CONSTANT)
  public:
    explicit Shortcuts(QString directory = {});
    QStringList actions() const;
    QVariantMap bindings() const;
    Q_INVOKABLE QString assign(const QString& action, int key, int modifiers);
    Q_INVOKABLE void reset();
  signals:
    void changed();

  private:
    QSettings prefs;
    QMap<QString, QKeySequence> keys;
};
} // namespace thickmarks
