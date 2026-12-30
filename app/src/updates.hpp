#pragma once
#include <QDeadlineTimer>
#include <QLockFile>
#include <QTemporaryDir>
#include <QTimer>
#include <memory>
#include <optional>

namespace thickmarks {
class Updates : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
  public:
    static std::optional<int> startup(int& argc, char** argv);
    enum class Start { Unmanaged, Managed, Applying };
    Start start();
    void finish();
    bool busy() const {
        return checking;
    }
    bool ready() const {
        return staged;
    }
    QString message() const {
        return status;
    }
    Q_INVOKABLE void check(bool manual = true);
    Q_INVOKABLE bool requestRestart();
  signals:
    void changed();

  private:
    bool alone() const;
    void complete(bool success);
    QTimer poll;
    QDeadlineTimer deadline;
    std::unique_ptr<QTemporaryDir> job;
    std::unique_ptr<QLockFile> session;
    bool checking = false;
    bool interactive = false;
    bool staged = false;
    bool restart = false;
    QString status;
};
} // namespace thickmarks
