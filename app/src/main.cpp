#include "pad.hpp"
#ifdef THICKMARKS_UPDATES
#include "updates.hpp"
#endif
#ifdef THICKMARKS_SKETCH
#include "sketch.hpp"
#include <QtWebEngineQuick/qtwebenginequickglobal.h>
#endif
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <optional>
int main(int argc, char** argv) {
#ifdef THICKMARKS_UPDATES
    if (auto result = thickmarks::Updates::startup(argc, argv))
        return *result;
#endif
#ifdef THICKMARKS_SKETCH
    QtWebEngineQuick::initialize();
#endif
    QGuiApplication app(argc, argv);
    app.setOrganizationName("ThickMarks");
    app.setApplicationName("ThickMarks");
    app.setApplicationVersion(QStringLiteral(THICKMARKS_VERSION));
    app.setWindowIcon(QIcon(":/icons/mark.svg"));
    QQuickStyle::setStyle("Basic");
    // A packaging check must never load a real recovery session or save user preferences.
    std::optional<QTemporaryDir> sandbox;
    if (app.arguments().contains("--smoke-test")) {
        sandbox.emplace();
        if (!sandbox->isValid())
            return 2;
        app.setOrganizationName("ThickMarksTests");
        app.setApplicationName("SmokeTest");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, sandbox->path());
    }
#ifdef THICKMARKS_UPDATES
    thickmarks::Updates updates;
    const bool checkPending = sandbox && app.arguments().contains("--check-pending-update");
    const auto state =
        sandbox && !checkPending ? thickmarks::Updates::Start::Unmanaged : updates.start();
    if (checkPending && !updates.ready())
        return 9;
    if (state == thickmarks::Updates::Start::Applying) {
        qWarning("ThickMarks is updating. Please try again shortly.");
        return 8;
    }
#endif
    thickmarks::Pad pad(sandbox ? sandbox->path() : QString{});
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("pad", &pad);
    engine.rootContext()->setContextProperty("files", &pad.files);
    QString startupPath;
    for (const auto& arg : app.arguments().sliced(1)) {
        if (!arg.isEmpty() && !arg.startsWith('-')) {
            startupPath = QFileInfo(arg).absoluteFilePath();
            break;
        }
    }
    QVariantMap initial{{"startupPath", startupPath}};
#ifdef THICKMARKS_UPDATES
    if (state == thickmarks::Updates::Start::Managed)
        initial.insert("updater", QVariant::fromValue(&updates));
#endif
    engine.setInitialProperties(initial);
    engine.loadFromModule("ThickMarks", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    if (sandbox) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        if (!window)
            return 3;
        if (!startupPath.isEmpty()) {
            auto name = QFileInfo(startupPath).fileName();
            bool opened =
                pad.files.named() && pad.files.name() == name && window->title().contains(name);
            QTimer::singleShot(0, &app, [opened] { QCoreApplication::exit(opened ? 0 : 7); });
            return app.exec();
        }
#ifdef THICKMARKS_SKETCH
        if (app.arguments().contains("--check-sketch")) {
            auto& grid = pad.files.grid;
            grid.addSketch();
            auto* bridge = qobject_cast<thickmarks::SketchBridge*>(grid.sketchBridge());
            if (!bridge || !bridge->available())
                return 5;
            QObject::connect(bridge, &thickmarks::SketchBridge::canvasReady, &app,
                             [&app] { app.exit(0); });
            QTimer::singleShot(20000, &app, [] { QCoreApplication::exit(6); });
            return app.exec();
        }
#endif
        QObject::connect(
            window, &QQuickWindow::frameSwapped, &app,
            [&] {
                if (!pad.busy() && pad.detail().value("value").toString() == "14 1/6\"")
                    app.exit(0);
            },
            Qt::QueuedConnection);
        QObject::connect(&pad, &thickmarks::Pad::detailChanged, window,
                         [window] { window->update(); });
        pad.edit("42.5 in / 3");
        QTimer::singleShot(15000, &app, [] { QCoreApplication::exit(4); });
        window->requestUpdate();
    }
    const auto result = app.exec();
#ifdef THICKMARKS_UPDATES
    if (!sandbox && result == 0)
        updates.finish();
#endif
    return result;
}
