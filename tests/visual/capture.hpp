#pragma once
#include "pad.hpp"
#include <QFontInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStyleHints>
#include <QtTest>

namespace visual {
inline bool enabled() {
    return qEnvironmentVariableIsSet("THICKMARKS_VISUAL_RUN");
}

inline QString directory() {
    return QDir(QStringLiteral(VISUAL_ROOT))
        .filePath(qEnvironmentVariable("THICKMARKS_VISUAL_RUN"));
}

inline void setup() {
    // Only accept the freshly created, empty run directory belonging to this build.
    const auto run = qEnvironmentVariable("THICKMARKS_VISUAL_RUN");
    QVERIFY(QRegularExpression("^run-[a-z0-9_]+$").match(run).hasMatch());
    QVERIFY(QDir(directory()).canonicalPath() == QDir::cleanPath(directory()));
    QVERIFY(QDir(directory()).isEmpty());
    QLocale::setDefault(QLocale::c());
    QGuiApplication::styleHints()->setCursorFlashTime(0);
#ifdef Q_OS_LINUX
    auto font = QGuiApplication::font();
    font.setFamily("DejaVu Sans");
    font.setPointSize(10);
    QGuiApplication::setFont(font);
#endif
}

inline bool fading(QQuickItem* item) {
    // Basic scrollbars hold their opacity for a while before fading out.
    if (item->inherits("QQuickScrollBar")) {
        auto thumb = item->property("contentItem").value<QQuickItem*>();
        if (thumb && thumb->opacity() > 0)
            return true;
    }
    for (auto child : item->childItems())
        if (child->isVisible() && fading(child))
            return true;
    return false;
}

inline void capture(QQuickWindow* window, thickmarks::Pad& pad, const QString& name) {
    const QDir dir(directory());
    QTest::mouseMove(window, QPoint(2, 2));
    QTRY_VERIFY2(!pad.busy(), qPrintable(name + " calculation still pending"));
    QVERIFY2(pad.files.flushAutomatic(), qPrintable(name + " could not flush autosave"));
    QTRY_VERIFY2(!fading(window->contentItem()), qPrintable(name + " scrollbar still active"));

    // Require consecutive equal frames after the scene graph renders the requested state.
    QSignalSpy rendered(window, &QQuickWindow::afterRendering);
    QImage frame;
    auto stable = [&] {
        if (rendered.isEmpty()) {
            window->update();
            return false;
        }
        auto next = window->grabWindow();
        rendered.clear();
        window->update();
        bool same = !next.isNull() && frame == next;
        frame = next;
        return same;
    };
    QVERIFY2(QTest::qWaitFor(stable, 5000), qPrintable(name + " no stable rendered frame"));
    QFile png(dir.filePath(name + ".png"));
    QVERIFY2(png.open(QIODevice::NewOnly | QIODevice::WriteOnly) && frame.save(&png, "PNG"),
             qPrintable(name + " PNG write failed " + png.errorString()));

    if (name == "desktop") {
        QJsonObject runtime{{"qt", qVersion()},
                            {"build", VISUAL_BUILD},
                            {"platform", QGuiApplication::platformName()},
                            {"renderer", window->rendererInterface()->graphicsApi() ==
                                                 QSGRendererInterface::Software
                                             ? "software"
                                             : "other"},
                            {"scale", window->devicePixelRatio()},
                            {"style", QQuickStyle::name()},
                            {"locale", QLocale().name()},
                            {"font", QFontInfo(QGuiApplication::font()).family()},
                            {"mono", QFontInfo(QFont(pad.mono())).family()}};
        auto data = QJsonDocument(runtime).toJson();
        QFile metadata(dir.filePath("runtime.json"));
        QVERIFY(metadata.open(QIODevice::NewOnly | QIODevice::WriteOnly));
        QCOMPARE(metadata.write(data), data.size());
    }
}
} // namespace visual
