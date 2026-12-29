#include "updates.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <Velopack.hpp>
#include <string_view>

namespace thickmarks {
namespace {
constexpr auto repository = "https://github.com/vincentlaucsb/ThickMarks";
constexpr auto workerFlag = "--thickmarks-update-worker";
constexpr auto lastCheck = "updates/lastSuccess";

QDir cache() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/updates");
}

#ifdef Q_OS_LINUX
// Keep AppImage packages in the user's own cache instead of a shared temporary directory.
Velopack::VelopackLocatorConfig linuxPaths() {
    const auto bin = QCoreApplication::applicationDirPath().toStdString();
    return {qEnvironmentVariable("APPIMAGE").toStdString(),
            bin + "/UpdateNix",
            cache().filePath("packages").toStdString(),
            bin + "/sq.version",
            bin,
            true};
}
#endif

Velopack::UpdateManager manager() {
    auto source = std::make_unique<Velopack::GithubSource>(repository);
#ifdef Q_OS_LINUX
    auto paths = linuxPaths();
    return Velopack::UpdateManager(std::move(source), nullptr, &paths);
#else
    return Velopack::UpdateManager(std::move(source));
#endif
}

int download() {
    try {
        auto client = manager();
        if (!client.UpdatePendingRestart()) {
            if (auto update = client.CheckForUpdates()) {
                const auto& asset = update->TargetFullRelease;
                if (asset.PackageId != "ThickMarks" || asset.SHA256.size() != 64)
                    return 1;
                client.DownloadUpdates(*update);
                if (!client.UpdatePendingRestart())
                    return 1;
            }
        }
        return 0;
    } catch (const std::exception& e) {
        qWarning("Update check failed: %s", e.what());
        return 1;
    }
}
} // namespace

std::optional<int> Updates::startup(int& argc, char** argv) {
    // The synchronous SDK runs network and download work in a disposable process.
    // Never open a window, lock a document or process startup hooks in that process.
    if (argc == 2 && std::string_view(argv[1]) == workerFlag) {
        QCoreApplication helper(argc, argv);
        helper.setOrganizationName("ThickMarks");
        helper.setApplicationName("ThickMarks");
        return download();
    }
#ifdef Q_OS_WIN
    // Installer hooks must finish before Qt initialization. Never replace a running editor.
    Velopack::VelopackApp::Build().SetAutoApplyOnStartup(false).Run();
#endif
    return std::nullopt;
}

bool Updates::start() {
    if (!QFileInfo::exists(QCoreApplication::applicationDirPath() + "/sq.version"))
        return false;
    try {
#ifdef Q_OS_LINUX
        if (!QFileInfo(qEnvironmentVariable("APPIMAGE")).isFile())
            return false;
        Velopack::VelopackApp::Build().SetLocator(linuxPaths()).SetAutoApplyOnStartup(false).Run();
#elif defined(Q_OS_MACOS)
        Velopack::VelopackApp::Build().SetAutoApplyOnStartup(false).Run();
#endif
        auto client = manager();
        if (client.GetAppId() != "ThickMarks" || !cache().mkpath("."))
            return false;
        session = std::make_unique<QLockFile>(
            cache().filePath(QString::number(QCoreApplication::applicationPid()) + ".lock"));
        session->setStaleLockTime(0);
        if (!session->tryLock()) {
            session.reset();
            return false;
        }
        staged = client.UpdatePendingRestart().has_value();
    } catch (const std::exception& e) {
        qWarning("Updates unavailable: %s", e.what());
        return false;
    }
    connect(&worker, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
        complete(exit == QProcess::NormalExit && code == 0);
    });
    connect(&worker, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false);
    });
    deadline.setSingleShot(true);
    connect(&deadline, &QTimer::timeout, &worker, &QProcess::kill);
    QTimer::singleShot(10000, this, [this] { check(false); });
    return true;
}

void Updates::check(bool manual) {
    if (staged || checking)
        return;
    const auto age =
        QSettings().value(lastCheck).toDateTime().secsTo(QDateTime::currentDateTimeUtc());
    if (!manual && QSettings().contains(lastCheck) && age >= 0 && age < 86400)
        return;
    checking = true;
    interactive = manual;
    status = manual ? tr("Checking for updates…") : QString{};
    emit changed();
    deadline.start(300000);
    worker.start(QCoreApplication::applicationFilePath(), {workerFlag});
}

void Updates::complete(bool success) {
    deadline.stop();
    checking = false;
    if (success) {
        try {
            staged = manager().UpdatePendingRestart().has_value();
            QSettings().setValue(lastCheck, QDateTime::currentDateTimeUtc());
        } catch (const std::exception&) {
            success = false;
        }
    }
    if (interactive)
        status =
            success ? tr("ThickMarks is up to date.") : tr("Update check failed. Try again later.");
    emit changed();
}

bool Updates::alone() const {
    // Windows Update.exe can stop other processes in this installation. Defer
    // until the last editor exits, even when two different projects are open.
    for (const auto& file : cache().entryList({"*.lock"}, QDir::Files)) {
        if (file == QString::number(QCoreApplication::applicationPid()) + ".lock")
            continue;
        QLockFile other(cache().filePath(file));
        other.setStaleLockTime(0);
        if (!other.tryLock())
            return false;
    }
    return true;
}

bool Updates::requestRestart() {
    restart = staged && alone();
    return restart;
}

void Updates::finish() {
    if (!session)
        return;
    if (worker.state() != QProcess::NotRunning) {
        worker.kill();
        worker.waitForFinished();
    }
    if (!alone())
        return;
    try {
        auto client = manager();
        if (auto pending = client.UpdatePendingRestart();
            pending && pending->PackageId == "ThickMarks")
            client.WaitExitThenApplyUpdates(*pending, false, restart);
    } catch (const std::exception& e) {
        qWarning("Could not start updater: %s", e.what());
    }
}
} // namespace thickmarks
