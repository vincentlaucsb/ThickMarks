#include "pad.hpp"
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
    thickmarks::Pad pad(sandbox ? sandbox->path() : QString{});
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("pad", &pad);
    engine.rootContext()->setContextProperty("files", &pad.files);
    engine.loadFromModule("ThickMarks", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    if (sandbox) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        if (!window)
            return 3;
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
    return app.exec();
}
