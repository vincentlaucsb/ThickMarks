#include "updates.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <Velopack.hpp>
#include <string_view>

namespace thickmarks {
namespace {
constexpr auto releases = "https://github.com/vincentlaucsb/ThickMarks/releases/latest/download";
#ifdef Q_OS_WIN
constexpr auto packageId = "ThickMarks.Free";
#else
constexpr auto packageId = "ThickMarks";
#endif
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
    // GitHub's stable asset URL serves both releases.<channel>.json and its
    // full package. A missing feed must be an error, not an empty result.
    auto source =
        std::make_unique<Velopack::HttpSource>(releases, Velopack::HttpOptions{{}, 120000});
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
        if (client.GetAppId() != packageId)
            return 1;
        if (!client.UpdatePendingRestart()) {
            if (auto update = client.CheckForUpdates()) {
                const auto& asset = update->TargetFullRelease;
                if (asset.PackageId != packageId || asset.SHA256.size() != 64)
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
    // The synchronous SDK runs network and download work in a detached process.
    // Never open a window, lock a document or process startup hooks in that process.
    if (argc == 3 && std::string_view(argv[1]) == workerFlag) {
        QCoreApplication helper(argc, argv);
        helper.setOrganizationName("ThickMarks");
        helper.setApplicationName("ThickMarks");
        const auto token = helper.arguments().at(2);
        if (!QRegularExpression("^check-[a-zA-Z0-9]+$").match(token).hasMatch())
            return 1;
        const int result = download();
        // The parent owns this temporary directory. It may already have exited.
        QFile done(cache().filePath(token + (result == 0 ? "/ok" : "/failed")));
        done.open(QIODevice::WriteOnly | QIODevice::NewOnly);
        return result;
    }
#ifdef Q_OS_WIN
    // Installer hooks must finish before Qt initialization. Never replace a running editor.
    Velopack::VelopackApp::Build().SetAutoApplyOnStartup(false).Run();
#endif
    return std::nullopt;
}

Updates::Start Updates::start() {
    if (!QFileInfo::exists(QCoreApplication::applicationDirPath() + "/sq.version"))
        return Start::Unmanaged;
    try {
#ifdef Q_OS_LINUX
        if (!QFileInfo(qEnvironmentVariable("APPIMAGE")).isFile())
            return Start::Unmanaged;
        Velopack::VelopackApp::Build().SetLocator(linuxPaths()).SetAutoApplyOnStartup(false).Run();
#elif defined(Q_OS_MACOS)
        Velopack::VelopackApp::Build().SetAutoApplyOnStartup(false).Run();
#endif
        auto client = manager();
        if (client.GetAppId() != packageId || !cache().mkpath("."))
            return Start::Unmanaged;
        QLockFile gate(cache().filePath("handoff"));
        if (!gate.tryLock(1000))
            return Start::Applying;
        session = std::make_unique<QLockFile>(
            cache().filePath(QString::number(QCoreApplication::applicationPid()) + ".lock"));
        session->setStaleLockTime(0);
        if (!session->tryLock()) {
            session.reset();
            return Start::Unmanaged;
        }
        staged = client.UpdatePendingRestart().has_value();
#ifdef Q_OS_WIN
        // Cover both the handoff before Update.exe takes its exclusive lock
        // and the replacement itself. Do not open a new editor in that window.
        if (staged) {
            const QFileInfo marker(cache().filePath("applying"));
            QFile lock(QCoreApplication::applicationDirPath() + "/../packages/.velopack_lock");
            if ((marker.exists() &&
                 marker.lastModified().secsTo(QDateTime::currentDateTime()) < 15) ||
                (lock.exists() && !lock.open(QIODevice::ReadOnly)))
                return Start::Applying;
        }
#endif
    } catch (const std::exception& e) {
        qWarning("Updates unavailable: %s", e.what());
        return Start::Unmanaged;
    }
    connect(&poll, &QTimer::timeout, this, [this] {
        if (QFileInfo::exists(job->filePath("ok")))
            complete(true);
        else if (QFileInfo::exists(job->filePath("failed")) || deadline.hasExpired())
            complete(false);
    });
    QTimer::singleShot(10000, this, [this] { check(false); });
    return Start::Managed;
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
    // Do not kill a partially finished download on exit. In particular the SDK
    // refreshes Update.exe in-place after verifying the Windows package.
    job = std::make_unique<QTemporaryDir>(cache().filePath("check-XXXXXX"));
    if (!job->isValid() ||
        !QProcess::startDetached(QCoreApplication::applicationFilePath(),
                                 {workerFlag, QFileInfo(job->path()).fileName()})) {
        complete(false);
        return;
    }
    deadline.setRemainingTime(300000);
    poll.start(500);
}

void Updates::complete(bool success) {
    poll.stop();
    job.reset();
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
            success ? tr("No newer release found.") : tr("Update check failed. Try again later.");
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
    if (!session || checking)
        return;
    QLockFile gate(cache().filePath("handoff"));
    if (!gate.tryLock() || !alone())
        return;
    try {
        auto client = manager();
        if (auto pending = client.UpdatePendingRestart();
            pending && pending->PackageId == packageId) {
#ifdef Q_OS_WIN
            QFile marker(cache().filePath("applying"));
            if (!marker.open(QIODevice::WriteOnly | QIODevice::Truncate))
                return;
            marker.write("1");
            marker.close();
#endif
            client.WaitExitThenApplyUpdates(*pending, false, restart);
        }
    } catch (const std::exception& e) {
        qWarning("Could not start updater: %s", e.what());
    }
}
} // namespace thickmarks
