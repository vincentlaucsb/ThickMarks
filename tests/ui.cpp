#include "../examples/workbench.hpp"
#include "cad.hpp"
#include "pad.hpp"
#include <thickmarks/views.hpp>
#ifdef THICKMARKS_SKETCH
#include "sketch.hpp"
#include <QQmlExpression>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>
#endif
#include "visual/capture.hpp"
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
using namespace thickmarks;
class Ui : public QObject {
    Q_OBJECT
    QTemporaryDir settings;
    QQuickItem* find(QQuickItem* root, const QString& name) {
        if (root->objectName() == name)
            return root;
        for (auto item : root->childItems())
            if (auto hit = find(item, name))
                return hit;
        return nullptr;
    }
  private slots:
    void initTestCase() {
        QVERIFY(settings.isValid());
        QCoreApplication::setOrganizationName("ThickMarksTest");
        QCoreApplication::setOrganizationDomain("tests.thickmarks.local");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        QQuickStyle::setStyle("Basic");
        if (visual::enabled())
            visual::setup();
    }
    void shortcutBindings() {
        QTemporaryDir dir;
        QVariantMap defaults;
        {
            Shortcuts keys(dir.path());
            defaults = keys.bindings();
            QVERIFY(!keys.assign("insert", Qt::Key_A, 0).isEmpty());
            QVERIFY(!keys.assign("insert", Qt::Key_C, Qt::ControlModifier).isEmpty());
            QVERIFY(!keys.assign("insert", Qt::Key_N, Qt::ControlModifier).isEmpty());
            QCOMPARE(keys.bindings(), defaults);
            QVERIFY(keys.assign("insert", Qt::Key_F6, 0).isEmpty());
            QVERIFY(keys.assign("create", Qt::Key_Backspace, 0).isEmpty());
        }
        Shortcuts keys(dir.path());
        QCOMPARE(keys.bindings()["insert"].toMap()["sequence"].toString(), "F6");
        QCOMPARE(keys.bindings()["create"].toMap()["sequence"].toString(), "");
        keys.reset();
        QCOMPARE(keys.bindings(), defaults);
    }
    void drawerTemplate() {
        QTemporaryDir dir;
        Documents docs(dir.path());
        auto& grid = docs.grid;
        docs.fromTemplate(QUrl("qrc:/plans/WorkbenchPullout.thickmarks"));
        QVERIFY(grid.isProject());
        auto first = grid.book.project.id;
        grid.activate(1);
        grid.go("B24");
        grid.commit("=ClearWidth - LeftRecess - RightRecess");
        QVERIFY(grid.checks().isEmpty());
        grid.activate(4);
        grid.go("A2");
        grid.commit("TRUE");
        QVERIFY(grid.checks().contains("Bottom width"));
        QVERIFY(grid.checks().contains("=Sizes.PanelWidth > Sizes.ClearWidth"));
        grid.history(false);
        QVERIFY(grid.checks().isEmpty());
        grid.history(false);
        grid.activate(2);
        grid.go("G4");
        grid.commit("1");
        auto url = QUrl::fromLocalFile(dir.filePath("plan.thickmarks"));
        docs.saveTemplate(url);
        QCOMPARE(grid.active().sheet->raw({3, 6}), std::string("1"));
        docs.fromTemplate(url);
        QVERIFY(!docs.named());
        QVERIFY(!docs.save(url));
        QVERIFY(first != grid.book.project.id);
        grid.activate(2);
        QCOMPARE(grid.active().sheet->raw({3, 6}), std::string("0"));
        grid.activate(1);
        grid.go("B2");
        grid.commit("24 in");
        auto second = grid.book.project.id;
        docs.fromTemplate(url);
        QVERIFY(second != grid.book.project.id);
        grid.activate(1);
        QCOMPARE(grid.active().sheet->raw({1, 1}), std::string("22 3/8 in"));
    }
    void syncSidecar() {
        QTemporaryDir dir;
        auto file = dir.filePath("a.b.thickmarks");
        auto model = dir.filePath("a.FCStd");
        QFile f(dir.filePath("a.b.sync.json"));
        CadSync log;
        log.open(file, "id");
        log.associate(model, "uid");
        for (int i = 1; i <= 105; ++i)
            log.synchronized("push", {{"Width", i}}, QByteArray(32, 'x'));
        log.imported("Width", 105, 103);
        log.open(file, "id");
        QCOMPARE(log.history().size(), 100);
        QCOMPARE(log.revision(), 106);
        QCOMPARE(log.baseline()["Width"].toInt(), 105);
        QCOMPARE(log.model(), model);
        QVERIFY(f.open(QIODevice::ReadOnly));
        auto root = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
        auto links = root["links"].toArray();
        QCOMPARE(links.first().toObject()["path"].toString(), "a.FCStd");
        QJsonObject extra{{"id", "second"}, {"future", 42}};
        links.prepend(extra);
        root["links"] = links;
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(root).toJson());
        f.close();
        log.open(file, "id");
        log.synchronized("push", {{"Width", 103}}, QByteArray(32, 'y'));
        QVERIFY(f.open(QIODevice::ReadOnly));
        auto updated = QJsonDocument::fromJson(f.readAll()).object()["links"].toArray();
        f.close();
        QCOMPARE(updated.size(), 2);
        QCOMPARE(updated.last().toObject(), extra);
        log.open(file, "other");
        QVERIFY(log.model().isEmpty());
        QVERIFY(!log.message().isEmpty());
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("broken");
        f.close();
        log.open(file, "id");
        QVERIFY(log.model().isEmpty());
        QVERIFY(!log.message().isEmpty());
    }
    void syncReopen() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir("bench"));
        auto file = dir.filePath("bench/Right.thickmarks");
        auto model = dir.filePath("bench/Bottom.FCStd");
        auto side = dir.filePath("bench/Right.sync.json");
        const bool real = qEnvironmentVariableIsSet("THICKMARKS_TEST_CAD");
        auto read = [](QString name) {
            QFile f(name);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray{};
        };
        auto wait = [](Cad* c) { QTRY_VERIFY_WITH_TIMEOUT(!c->state()["busy"].toBool(), 15000); };
        QUrl plan("qrc:/plans/WorkbenchPullout.thickmarks");
        {
            Documents d(dir.filePath("app"));
            d.fromTemplate(plan);
            auto cad = qobject_cast<Cad*>(d.grid.inspection());
            if (real) {
                cad->link(QUrl::fromLocalFile(model), true);
                wait(cad);
                QVERIFY2(cad->state()["current"].toBool(),
                         qPrintable(cad->state()["status"].toString()));
                cad->automatic(true);
            }
            QVERIFY(d.save(QUrl::fromLocalFile(file)));
            if (!real) {
                CadSync fixture;
                fixture.open(file, QString::fromStdString(d.grid.book.project.id));
                fixture.associate(model, "uid");
                fixture.synchronized("create", {{"PanelWidth", 517.525}}, QByteArray(32, 'x'));
            }
            QVERIFY(QFileInfo::exists(side));
        }
        auto initial = read(side);
        auto original = read(model);
        QVERIFY(QDir(dir.path()).rename("bench", "moved"));
        file = dir.filePath("moved/Right.thickmarks");
        side = dir.filePath("moved/Right.sync.json");
        model = dir.filePath("moved/Bottom.FCStd");
        Documents d(dir.filePath("app"));
        auto reopen = [&] { d.open(QUrl::fromLocalFile(file)); };
        reopen();
        auto cad = qobject_cast<Cad*>(d.grid.inspection());
        QCOMPARE(cad->state()["path"].toString(), model);
        QCOMPARE(cad->state()["syncRevision"].toInt(), 1);
        QVERIFY(!cad->state()["live"].toBool());
        QVERIFY(!cad->state()["busy"].toBool());
        if (real) {
            cad->resume();
            wait(cad);
            QVERIFY2(cad->state()["current"].toBool(),
                     qPrintable(cad->state()["status"].toString()));
            QCOMPARE(read(side), initial);
            QCOMPARE(read(model), original);
            cad->edit("GrooveWidth", "15 mm");
            QVERIFY(d.save({}));
            Documents peer(dir.filePath("peer"));
            peer.fromTemplate(plan);
            auto writer = qobject_cast<Cad*>(peer.grid.inspection());
            writer->link(QUrl::fromLocalFile(model), false);
            wait(writer);
            writer->edit("GrooveWidth", "14 mm");
            writer->run("push");
            wait(writer);
            QVERIFY(writer->state()["current"].toBool());
            auto remote = read(model);
            reopen();
            cad->resume();
            wait(cad);
            QVERIFY(cad->state()["diff"].toString().contains("both changed"));
            cad->run("push");
            wait(cad);
            QVERIFY(cad->state()["conflict"].toBool());
            QCOMPARE(read(model), remote);
            QCOMPARE(read(side), initial);
            cad->pull("GrooveWidth");
            QCOMPARE(cad->state()["syncRevision"].toInt(), 2);
            QVERIFY(d.save({}));
            reopen();
            cad->run("push");
            wait(cad);
            QVERIFY(cad->state()["current"].toBool());
            QCOMPARE(cad->state()["syncRevision"].toInt(), 3);
            original = read(model);
        }
        auto copy = QUrl::fromLocalFile(dir.filePath("Template.thickmarks"));
        d.saveTemplate(copy);
        d.fromTemplate(copy);
        QVERIFY(cad->state()["path"].toString().isEmpty());
        QVERIFY(!QFileInfo::exists(dir.filePath("Template.sync.json")));
        reopen();
        auto archive = read(file);
        cad->unlink();
        reopen();
        QVERIFY(cad->state()["path"].toString().isEmpty());
        QCOMPARE(read(file), archive);
        QCOMPARE(read(model), original);
        QVERIFY(QFile::remove(side));
        reopen();
        QVERIFY(d.grid.isProject());
        QVERIFY(cad->state()["path"].toString().isEmpty());
    }
    void drawerInspection_data() {
        QTest::addColumn<bool>("custom");
        QTest::newRow("pullout") << false;
        QTest::newRow("freeform") << true;
    }
    void drawerInspection() {
        QFETCH(bool, custom);
        QTemporaryDir dir;
        Pad pad(dir.path());
        auto& files = pad.files;
        auto& grid = files.grid;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("pad", &pad);
        engine.rootContext()->setContextProperty("files", &files);
        engine.load(QUrl::fromLocalFile(QStringLiteral(QML_MAIN)));
        QVERIFY(!engine.rootObjects().isEmpty());
        if (custom) {
            Project p;
            auto& d = p.add("Mine", true);
            const std::vector<std::pair<std::string, std::string>> cells = {
                {"Opening", "22 3/8 in"},
                {"LeftSlide", "1/2 in"},
                {"RightSlide", "1/2 in"},
                {"OutsideWidth", "=Opening-(LeftSlide+RightSlide)"},
                {"Stock", "3/4 in"},
                {"LeftWall", "=Stock"},
                {"RightWall", "=Stock"},
                {"FrontWall", "=Stock"},
                {"BackWall", "=Stock"},
                {"OutsideDepth", "20 in"},
                {"WallHeight", "3 in"},
                {"LeftRecess", "1/4 in"},
                {"RightRecess", "1/4 in"},
                {"FrontRecess", "1/4 in"},
                {"BackRecess", "1/4 in"},
                {"GrooveOffset", "1/4 in"},
                {"GrooveWidth", "1/2 in"},
                {"PanelStock", "1/2 in"},
                {"WidthClearance", "0 in"},
                {"DepthClearance", "0 in"},
                {"ClearWidth", "=OutsideWidth-(RightWall+LeftWall)"},
                {"ClearDepth", "=OutsideDepth-(BackWall+FrontWall)"},
                {"PanelWidth", "=LeftRecess+RightRecess+ClearWidth-WidthClearance"},
                {"PanelDepth", "=FrontRecess+BackRecess+ClearDepth-DepthClearance"}};
            int row = 0;
            for (auto& [alias, src] : cells) {
                d.sheet->set({row, 0}, src);
                d.alias({row++, 0}, alias);
            }
            auto& cut = p.add("Saw", true, "Part,Length,Completed\nOSB,=Mine.PanelWidth,0");
            mapView(cut, "Shop", "cutlist", {{"label", 0}, {"length", 1}, {"completed", 2}}, true);
            p.add("Checks", true,
                  "Enabled,Name,Condition,Message\nFALSE,Span,=Mine.PanelWidth>Mine.ClearWidth,"
                  "Check my span");
            grid.load(std::move(p), true);
        } else
            files.fromTemplate(QUrl("qrc:/plans/WorkbenchPullout.thickmarks"));
        QVERIFY(QMetaObject::invokeMethod(engine.rootObjects().first(), "inspect"));
        QQuickWindow* pane = nullptr;
        for (auto* win : QGuiApplication::allWindows())
            if (win->objectName() == "inspectionWindow")
                pane = qobject_cast<QQuickWindow*>(win);
        QVERIFY(pane);
        QVERIFY(QTest::qWaitForWindowExposed(pane));
        auto* canvas = find(pane->contentItem(), "modelSection");
        QVERIFY(canvas);
        if (canvas->width() > pane->width() - 36)
            pane->resize(qCeil(canvas->width()) + 36, pane->height());
        auto cad = qobject_cast<Cad*>(grid.inspection());
        QVERIFY(cad);
        if (custom) {
            grid.activate(1);
            grid.go("A2");
            cad->bind("Bottom", true);
            cad->locate("Bottom", true);
            QCOMPARE(grid.info()["address"].toString(), "A2");
        }
        cad->locate("PanelWidth", false);
        grid.alias("BottomSpan");
        grid.action("sort");
        cad->locate("PanelWidth", false);
        grid.action("insertrow");
        cad->locate("PanelWidth", false);
        QCOMPARE(grid.info()["alias"].toString(), "BottomSpan");
        auto cut = [&](int eighths) {
            auto& d = grid.book.project.documents.at(custom ? 1 : 2);
            Projection v(grid.book, d, d.meta.views.at(0));
            auto key = v.target(v.order.back(), "length");
            QCOMPARE(grid.book.value(key).number.in("in").compare(Rational(eighths, 8)), 0);
            QVERIFY(v.progress(v.order.back()).warning.empty());
        };
        cut(163);
        QString bad = "=ClearWidth - LeftRecess - RightRecess";
        cad->edit("PanelWidth", bad);
        cut(155);
        grid.history(false);
        cut(163);
        if (!qEnvironmentVariableIsSet("THICKMARKS_TEST_CAD"))
            return;
        auto wait = [&] {
            QTRY_VERIFY_WITH_TIMEOUT(!cad->state()["busy"].toBool(), 35000);
            QVERIFY2(cad->state()["status"].toString().startsWith("Recomputed"),
                     qPrintable(cad->state()["status"].toString()));
        };
        auto path = QUrl::fromLocalFile(dir.filePath("Test.FCStd"));
        cad->link(path, true);
        wait();
        const auto point = [&](double inches) {
            auto scale = canvas->property("scaleFactor").toDouble() * 25.4;
            return canvas->mapToScene(canvas->boundingRect().center() +
                                      QPointF((inches - 10.6875) * scale, scale));
        };
        auto capture = [&](QString slug, double width) {
            auto b = cad->geometry()["Bottom"].toMap()["bounds"].toList();
            QCOMPARE(b.size(), 6);
            QVERIFY(cad->state()["current"].toBool());
            QVERIFY(qAbs(b[3].toDouble() - b[0].toDouble() - width * 25.4) < 0.00001);
            QTest::qWait(200);
            auto shot = pane->grabWindow();
            const auto ratio = shot.devicePixelRatio();
            auto sample = [&](double inches) {
                return shot.pixelColor((point(inches) * ratio).toPoint());
            };
            // Probe both spaces between the inside faces and the short panel.
            // The same screen positions should contain panel after undo.
            auto panel = sample(10);
            QVERIFY(panel.red() > panel.blue() + 50);
            for (double x : {.875, 20.5}) {
                auto color = sample(x);
                if (slug == "subtract")
                    QVERIFY(color.red() > 235 && color.green() > 235 && color.blue() > 235);
                else
                    QCOMPARE(color, panel);
            }
            if (qEnvironmentVariableIsSet("THICKMARKS_SHOT")) {
                auto prefix = qEnvironmentVariable("THICKMARKS_SHOT") + (custom ? "-custom" : "");
                auto rect = canvas->mapRectToScene(canvas->boundingRect());
                rect = QRectF(rect.topLeft() * ratio, rect.size() * ratio);
                QVERIFY(shot.copy(rect.toRect()).save(prefix + "-" + slug + ".png"));
                QVERIFY(shot.save(prefix + "-" + slug + "-ui.png"));
            }
        };
        capture("add", 20.375);
        cad->automatic(true);
        auto* formula = find(pane->contentItem(), "modelFormula");
        auto* apply = find(pane->contentItem(), "applyFormula");
        QVERIFY(formula && apply);
        formula->forceActiveFocus();
        formula->setProperty("text", bad);
        QTest::mouseClick(pane, Qt::LeftButton, {},
                          apply->mapToScene(apply->boundingRect().center()).toPoint());
        cut(155);
        QTRY_VERIFY_WITH_TIMEOUT(cad->state()["shown"] == cad->state()["revision"], 10000);
        capture("subtract", 19.375);
        canvas->setProperty("measuring", true);
        for (double x : {.5, 1.0})
            QTest::mouseClick(pane, Qt::LeftButton, {}, point(x).toPoint());
        QVERIFY2(canvas->property("measurement").toString().contains("12.700 mm"),
                 qPrintable(canvas->property("measurement").toString()));
        canvas->setProperty("measuring", false);
        auto previous = cad->geometry();
        QVERIFY(grid.checks().isEmpty());
        grid.activate(custom ? 2 : 4);
        grid.go("A2");
        grid.commit("TRUE");
        QVERIFY(grid.checks().contains("BottomSpan"));
        QCOMPARE(cad->geometry(), previous);
        grid.history(false);
        QVERIFY(grid.checks().isEmpty());
        cad->locate("PanelWidth", false);
        grid.history(false);
        grid.history(true);
        grid.history(false);
        QTRY_VERIFY_WITH_TIMEOUT(cad->state()["shown"] == cad->state()["revision"], 10000);
        cut(163);
        capture("undo", 20.375);
        if (!custom) {
            auto history = find(pane->contentItem(), "showSyncHistory");
            QVERIFY(history && history->isEnabled());
            QTest::mouseClick(pane, Qt::LeftButton, {},
                              history->mapToScene(history->boundingRect().center()).toPoint());
            auto dialog = pane->findChild<QObject*>("syncHistory");
            QVERIFY(dialog);
            QTRY_VERIFY(dialog->property("visible").toBool());
            QTest::qWait(150);
            if (qEnvironmentVariableIsSet("THICKMARKS_SHOT")) {
                auto shot = pane->grabWindow();
                QRect rect(0, 0,
                           qRound(dialog->property("width").toReal() * shot.devicePixelRatio()),
                           qRound(dialog->property("height").toReal() * shot.devicePixelRatio()));
                rect.moveCenter(shot.rect().center());
                QVERIFY(
                    shot.copy(rect).save(qEnvironmentVariable("THICKMARKS_SHOT") + "-history.png"));
            }
            QVERIFY(QMetaObject::invokeMethod(dialog, "close"));
        }
        if (!custom)
            cad->edit("WidthClearance", "1/16 in");
        if (custom) {
            grid.go("WidthClearance");
            grid.commit("1/16 in");
        }
        QTRY_VERIFY_WITH_TIMEOUT(cad->state()["shown"] == cad->state()["revision"], 10000);
        capture("clearance", 20.3125);
        QVERIFY(grid.checks().isEmpty());
        grid.history(false);
        QTRY_VERIFY_WITH_TIMEOUT(cad->state()["shown"] == cad->state()["revision"], 10000);
        if (!custom) {
            for (auto key : {"depth", "orbit", "width"}) {
                canvas->setProperty("axis", key);
                QTest::qWait(150);
                if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
                    QVERIFY(pane->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") + "-" +
                                                    key + ".png"));
            }
        }
        cad->automatic(false);
        if (!custom) {
            Documents peer(dir.filePath("other"));
            peer.fromTemplate(QUrl("qrc:/plans/WorkbenchPullout.thickmarks"));
            auto other = qobject_cast<Cad*>(peer.grid.inspection());
            other->link(path, false);
            QTRY_VERIFY_WITH_TIMEOUT(!other->state()["busy"].toBool(), 10000);
            other->edit("GrooveWidth", "14 mm");
            other->run("push");
            QTRY_VERIFY_WITH_TIMEOUT(!other->state()["busy"].toBool(), 10000);
            QVERIFY(other->state()["status"].toString().startsWith("Recomputed"));
            QTest::qWait(100);
            cad->edit("GrooveWidth", "15 mm");
            cad->edit("PanelWidth", bad);
            cad->run("push");
            QTRY_VERIFY_WITH_TIMEOUT(!cad->state()["busy"].toBool(), 10000);
            QVERIFY(cad->state()["diff"].toString().contains("both changed"));
            cad->pull("PanelWidth");
            cad->pull("GrooveWidth");
            cad->locate("GrooveWidth", false);
            QCOMPARE(
                grid.book
                    .value({grid.active().info.id, grid.active().lookup("GrooveWidth").value()})
                    .number.in("mm")
                    .compare(14),
                0);
            cut(155);
            cad->run("push");
            wait();
        }
        cad->edit("PanelWidth", "=0 in");
        cad->run("push");
        QTRY_VERIFY_WITH_TIMEOUT(!cad->state()["busy"].toBool(), 10000);
        QVERIFY(cad->state()["status"].toString().contains("Bottom"));
        QVERIFY(cad->state()["shown"] != cad->state()["revision"]);
        grid.history(false);
        cad->run("push");
        cad->cancel();
        QVERIFY(!cad->state()["current"].toBool());
        QVERIFY(!cad->state()["busy"].toBool());
    }
    void fileSafety() {
        QTemporaryDir dir;
        Documents docs(dir.path());
        docs.modify("3/4\" # stock");
        QVERIFY(!docs.save(QUrl::fromLocalFile(dir.filePath("recovery.thickmarks"))));
        QVERIFY(docs.dirty());
        auto url = QUrl::fromLocalFile(dir.filePath("new.thickmarks"));
        QVERIFY(docs.save(url));
        QVERIFY(!docs.dirty());
        docs.modify("changed without saving");
        docs.recover();
        QFile original(url.toLocalFile());
        QVERIFY(original.open(QIODevice::ReadOnly));
        QCOMPARE(original.readAll(), QByteArray("3/4\" # stock"));
        docs.discard();
    }
    void recovery() {
        QTemporaryDir dir;
        {
            Documents files(dir.path());
            files.modify("3′");
            files.recover();
        }
        Documents files(dir.path());
        QSignalSpy loaded(&files, &Documents::loaded);
        files.restore();
        QCOMPARE(loaded.size(), 1);
        QCOMPARE(loaded.first().first().toString(), "3′");
        QVERIFY(files.dirty());
        files.discard();
    }
    void unreadableRecoverySurvivesNewWork() {
        QTemporaryDir dir;
        QFile backup(dir.filePath("recovery.thickmarks"));
        QVERIFY(backup.open(QIODevice::WriteOnly));
        const QByteArray damaged = "PK\003\004unfinished project";
        QCOMPARE(backup.write(damaged), damaged.size());
        backup.close();
        Documents files(dir.path());
        QSignalSpy failures(&files, &Documents::failed);
        QVERIFY(!files.start({}).isEmpty());
        QCOMPARE(failures.size(), 1);
        files.modify("12 in / 3");
        files.recover();
        QVERIFY(files.save(QUrl::fromLocalFile(dir.filePath("new.thickscratch"))));
        QVERIFY(backup.open(QIODevice::ReadOnly));
        QCOMPARE(backup.readAll(), damaged);
    }
    void explorerLaunch() {
        QTemporaryDir dir;
        auto path = dir.filePath(QString::fromUtf8("Drawer #1 \xE6\x9C\xA8.thickmarks"));
        Project project;
        project.add("Calculation", false, "15 in / 2");
        project.add("Stock", true, "3 in");
        saveProject(project, std::filesystem::path(path.toStdU16String()));
        {
            Documents prior(dir.path());
            prior.modify("unsaved work");
            prior.recover();
        }
        Documents files(dir.path());
        QVERIFY(!files.start(path).isEmpty());
        QCOMPARE(files.name(), QFileInfo(path).fileName());
        QVERIFY(files.named() && !files.dirty() && !files.autoSave());
        QCOMPARE(files.grid.tabs().size(), 2);
        QCOMPARE(files.grid.padDocument()->text, "15 in / 2");
        files.modify("another calculation");
        files.recover();
        files.discard();
        Documents recovery(dir.path());
        recovery.start({});
        QCOMPARE(recovery.grid.padDocument()->text, "unsaved work");
        QVERIFY(recovery.dirty());
        Documents another(dir.path());
        another.start(path);
        QVERIFY(another.named());
        QFile legacy(dir.filePath("Legacy pad.thickmarks"));
        QVERIFY(legacy.open(QIODevice::WriteOnly));
        legacy.write("6 in / 2");
        legacy.close();
        Documents text(dir.path());
        text.start(legacy.fileName());
        QCOMPARE(text.grid.active().text, "6 in / 2");
        QVERIFY(!text.quickPad());
        QSignalSpy failures(&text, &Documents::failed);
        text.start(dir.filePath("missing.thickmarks"));
        QCOMPARE(failures.count(), 1);
        QCOMPARE(text.grid.active().text, "6 in / 2");
    }
    void quickPadPersistence() {
        QTemporaryDir dir;
        {
            Documents first(dir.path());
            first.start({});
            QVERIFY(first.quickPad());
            first.modify("width = 5 in\nwidth * 2");
            QTRY_VERIFY(!first.dirty());
            QVERIFY(first.recent().empty());
            Documents other(dir.path());
            QSignalSpy warnings(&other, &Documents::failed);
            other.openQuickPad();
            QVERIFY(!other.quickPad());
            QCOMPARE(warnings.count(), 1);
            first.modify("48 in / 3");
            QVERIFY(first.flushAutomatic());
            first.create();
            QVERIFY(!first.quickPad());
        }
        Documents reopened(dir.path());
        reopened.start({});
        QVERIFY(reopened.quickPad());
        QCOMPARE(reopened.grid.active().text, "48 in / 3");
        QVERIFY(!reopened.dirty());
        reopened.modify("");
        QTRY_VERIFY(!reopened.dirty());
        reopened.create();
        reopened.openQuickPad();
        QVERIFY(reopened.grid.active().text.empty());
        reopened.modify("18 in");
        QVERIFY(reopened.flushAutomatic());
        reopened.grid.add(true);
        QVERIFY(!reopened.quickPad());
        QVERIFY(reopened.dirty());
        reopened.grid.commit("4 in");
        reopened.recover();
        reopened.openQuickPad();
        QCOMPARE(reopened.grid.active().text, "18 in");
    }
    void quickPadClose() {
        QTemporaryDir dir;
        {
            Pad pad(dir.path());
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("pad", &pad);
            engine.rootContext()->setContextProperty("files", &pad.files);
            engine.load(QUrl::fromLocalFile(QStringLiteral(QML_MAIN)));
            QVERIFY(!engine.rootObjects().empty());
            auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
            window->resize(940, 680);
            window->setProperty("theme", 2);
            QVERIFY(QTest::qWaitForWindowExposed(window));
            auto editor = find(window->contentItem(), "editor");
            QVERIFY(editor && editor->hasActiveFocus());
            editor->setProperty("text", "49 3/8 in / 3");
            QTRY_VERIFY(!pad.busy());
            if (qEnvironmentVariableIsSet("THICKMARKS_SHOT")) {
                QTest::qWait(750);
                window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") + ".quick.png");
            }
            editor->setProperty("text", "14 in / 2");
            QVERIFY(pad.files.dirty());
            QVERIFY(window->close());
        }
        Documents again(dir.path());
        again.start({});
        QVERIFY(again.quickPad() && !again.dirty());
        QCOMPARE(again.grid.active().text, "14 in / 2");
    }
    void sidebarAndAutosave() {
        QTemporaryDir dir;
        Pad pad(dir.path());
        auto& files = pad.files;
        auto& g = files.grid;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("pad", &pad);
        engine.rootContext()->setContextProperty("files", &files);
        engine.load(QUrl::fromLocalFile(QStringLiteral(QML_MAIN)));
        QVERIFY(!engine.rootObjects().empty());
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        window->resize(1180, 780);
        window->setProperty("theme", 1);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto item = [&](QString name) { return find(window->contentItem(), name); };
        auto click = [&](QString name) {
            QTRY_VERIFY(item(name) && item(name)->isVisible() && item(name)->width() > 0);
            QTest::qWait(60);
            auto button = item(name);
            QTest::mouseClick(window, Qt::LeftButton, {},
                              button->mapToScene(button->boundingRect().center()).toPoint());
        };
        QVERIFY(files.quickPad());
        auto editor = item("editor");
        editor->setProperty("text", "width=6 in\nwidth*3");
        QTRY_VERIFY(!pad.busy());
        click("clearPad");
        QCOMPARE(editor->property("text").toString(), "");
        click("undoClear");
        QCOMPARE(editor->property("text").toString(), "width=6 in\nwidth*3");
        QVERIFY(files.flushAutomatic());
        g.add(true);
        g.rename("Stock");
        g.commit("12 in");
        g.activate(0);
        click("showItems");
        click("membershipStock");
        QTRY_VERIFY(g.hasPad() && g.isSheet());
        QCOMPARE(g.tabs().size(), 2);
        editor->setProperty("text", "Stock.A1 / 2");
        QTRY_COMPARE(pad.detail()["value"].toString(), "6\"");
        auto path = dir.filePath("Joint.thickmarks");
        QVERIFY(files.save(QUrl::fromLocalFile(path)));
        QVERIFY(!files.autoSave());
        click("autoSave");
        QTRY_VERIFY(files.autoSave());
        g.activate(1);
        g.commit("16 in");
        g.activate(0);
        QTRY_COMPARE(pad.detail()["value"].toString(), "8\"");
        QTRY_VERIFY(!files.dirty());
        if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
            window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") + ".files.png");
        files.open(QUrl::fromLocalFile(path));
        QVERIFY(g.hasPad() && g.isSheet() && !files.autoSave());
        QCOMPARE(g.active().sheet->raw({0, 0}), "16 in");
        click("membershipStock");
        QTRY_VERIFY(!g.isSheet() && g.hasPad());
        QCOMPARE(g.tabs().size(), 2);
        g.activate(1);
        QCOMPARE(g.active().sheet->raw({0, 0}), "16 in");
        files.setAutoSave(true);
        g.commit("24 in");
        QFile changed(path);
        QVERIFY(changed.open(QIODevice::WriteOnly | QIODevice::Truncate));
        changed.write("external edit");
        changed.close();
        QSignalSpy failure(&files, &Documents::failed);
        QVERIFY(!files.flushAutomatic());
        QCOMPARE(failure.size(), 1);
        QVERIFY(!files.autoSave() && files.dirty());
        QVERIFY(changed.open(QIODevice::ReadOnly));
        QCOMPARE(changed.readAll(), QByteArray("external edit"));
    }
    void projectWriter() {
        QTemporaryDir dir;
        Pad pad(dir.path());
        auto& files = pad.files;
        files.grid.add(true);
        auto url = QUrl::fromLocalFile(dir.filePath("stock.thickmarks"));
        QVERIFY(files.projectPath().isEmpty());
        QVERIFY(files.save(url));
        QCOMPARE(files.projectPath(), url.toLocalFile());
        auto before = files.projectRevision();
        QCOMPARE(before.size(), 32);
        files.grid.commit("12 in");
        files.projectWriter = [](const QString&, const QByteArray&) -> bool {
            throw std::runtime_error("Save declined");
        };
        QVERIFY(!files.save({}));
        QVERIFY(files.dirty());
        QCOMPARE(files.projectRevision(), before);
        files.projectWriter = [](const QString&, const QByteArray&) { return false; };
        QVERIFY(files.save({}));
        QVERIFY(files.projectRevision() != before);
        auto after = files.projectRevision();
        files.open(url);
        QCOMPARE(files.projectRevision(), after);
    }
    void documentLimits() {
        QTemporaryDir dir;
        Pad pad(dir.path());
        auto& files = pad.files;
        auto url = QUrl::fromLocalFile(dir.filePath("stock.thickmarks"));
        files.modify("original");
        QVERIFY(files.save(url));
        files.modify("recoverable");
        files.recover();
        QSignalSpy failures(&files, &Documents::failed);
        for (const auto& invalid :
             {QString(10000, '\n'), QString(10000, '\r'),
              QString(2 * 1024 * 1024 + 1, QChar(0x00e9)), QString(1, QChar::Null)}) {
            files.modify(invalid);
            failures.clear();
            QVERIFY(!files.save(url));
            QVERIFY(files.dirty());
            QCOMPARE(failures.count(), 1);
            QFile original(url.toLocalFile());
            QVERIFY(original.open(QIODevice::ReadOnly));
            QCOMPARE(original.readAll(), QByteArray("original"));
            QFile backup(dir.filePath("recovery.thickmarks"));
            QVERIFY(backup.open(QIODevice::ReadOnly));
            QCOMPARE(backup.readAll(), QByteArray("recoverable"));
            pad.edit(invalid);
            QTRY_VERIFY(!pad.busy());
            QCOMPARE(pad.detail()["error"].toString(), failures.first().first().toString());
            QFile input(dir.filePath("external.txt"));
            QVERIFY(input.open(QIODevice::WriteOnly));
            QVERIFY(input.write(invalid.toUtf8()) > 0);
            input.close();
            files.open(QUrl::fromLocalFile(input.fileName()));
            QCOMPARE(failures.count(), 2);
            QCOMPARE(failures.last(), failures.first());
            QVERIFY(files.dirty());
        }
        QVERIFY(Documents::validate(QByteArray(Documents::maxBytes, 'x')));
        QVERIFY(Documents::validate(QByteArray(9999, '\n')));
        QCOMPARE(*Documents::validate("one\r\ntwo\rthree"), QByteArray("one\ntwo\nthree"));
    }
    void standaloneFiles() {
        QTemporaryDir dir;
        Documents files(dir.path());
        auto path = [&](QString name) { return QUrl::fromLocalFile(dir.filePath(name)); };
        files.modify("23 1/4 in");
        QVERIFY(files.save(path("手.thickscratch")));
        files.create();
        files.open(path("手.thickscratch"));
        QCOMPARE(files.grid.active().text, std::string("23 1/4 in"));
        QVERIFY(files.save(path("legacy.thickmarks")));
        files.grid.add(true);
        QVERIFY(!files.save({}));
        QVERIFY(files.dirty());
        QVERIFY(files.save(path("Bench.thickmarks")));
        files.open(path("legacy.thickmarks"));
        QVERIFY(!files.grid.isProject());
        QFile data(dir.filePath("parts.tsv"));
        QVERIFY(data.open(QIODevice::WriteOnly));
        data.write("002\tabc\t3\r\n004\tdef\t2\r\n");
        data.close();
        files.open(path("parts.tsv"));
        files.grid.select(1, 2);
        files.grid.commit("5");
        QVERIFY(files.save({}));
        QVERIFY(data.open(QIODevice::ReadOnly));
        QCOMPARE(data.readAll(), "002\tabc\t3\r\n004\tdef\t5\r\n");
    }
    void undoBeforeExit() {
        QTemporaryDir dir;
        {
            Documents files(dir.path());
            files.modify("saved");
            QVERIFY(files.save(QUrl::fromLocalFile(dir.filePath("project.thickmarks"))));
            files.modify("unsaved");
            files.recover();
            QVERIFY(QFile::exists(dir.filePath("recovery.thickmarks")));
            files.modify("saved");
            QVERIFY(!files.dirty());
        }
        Documents reopened(dir.path());
        QSignalSpy loaded(&reopened, &Documents::loaded);
        reopened.restore();
        QVERIFY(loaded.empty());
    }
    void desktop() {
        QTemporaryDir dir;
        Pad pad(dir.path());
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("pad", &pad);
        engine.rootContext()->setContextProperty("files", &pad.files);
        engine.load(QUrl::fromLocalFile(QStringLiteral(QML_MAIN)));
        QVERIFY(!engine.rootObjects().empty());
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(1180, 780);
        window->setProperty("theme", 1);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto item = [&](QString name) { return find(window->contentItem(), name); };
        auto click = [&](QString name) {
            auto button = item(name);
            QVERIFY2(button, qPrintable(name));
            QTest::mouseClick(window, Qt::LeftButton, {},
                              button->mapToScene(button->boundingRect().center()).toPoint());
        };
        auto editor = item("editor");
        QVERIFY(editor);
        auto type = [&](QString source) {
            editor->setProperty("text", source);
            editor->setProperty("cursorPosition", source.size());
        };
        auto value = [&] { return pad.detail()["value"].toString(); };
        type("voltage=120v\ncurrent=8a\nduration=40 "
             "hours\nenergy=voltage*current*duration\ncost=energy*$0.14/kWh");
        QTRY_COMPARE(value(), "$5.376");
        QTRY_VERIFY(item("row3"));
        click("row3");
        QTRY_COMPARE(value(), "38.4 kWh");
        QTest::qWait(50);
        click("convert_MJ");
        QTRY_COMPARE(value(), "138.24 MJ");
        type("voltage=120v\ncurrent=10a\nduration=40 "
             "hours\nenergy=voltage*current*duration\ncost=energy*$0.14/kWh");
        QTRY_COMPARE(value(), "$6.72");
        type("1 cup");
        QTRY_COMPARE(value(), "1 cup");
        // Wait for the Flow to position the buttons before clicking.
        QTRY_VERIFY(item("convert_floz") && !item("convert_floz")->position().isNull());
        click("convert_floz");
        QTRY_COMPARE(value(), "8 fl oz");
        type("$39.00/5 gallons\n$39/5 gallons");
        QTRY_COMPARE(value(), "$7.8/gal");
        QCOMPARE(pad.rows().size(), 2);
        for (const auto& row : pad.rows())
            QCOMPARE(row.toMap()["result"].toString(), "$7.8/gal");
        QString drawer =
            "# Kitchen cart drawer layout\n\nopening = 18 1/2\"\nslides = 1/2\"\nplywood = "
            "23/32\"\ndrawerWidth = opening - 2 * slides\ninsideWidth = drawerWidth - 2 * plywood";
        type(drawer);
        QTRY_COMPARE(value(), "16 1/16\"");
        auto url = QUrl::fromLocalFile(dir.filePath("cart.thickmarks"));
        QVERIFY(pad.files.save(url));
        pad.files.create();
        pad.files.open(url);
        QCOMPARE(editor->property("text").toString(), drawer);
        QTRY_VERIFY(!pad.busy());
        QCOMPARE(value(), "16 1/16\"");
        pad.exportFile(QUrl::fromLocalFile(dir.filePath("cart.md")));
        QFile md(dir.filePath("cart.md"));
        QVERIFY(md.open(QIODevice::ReadOnly));
        QVERIFY(md.readAll().contains("16 1/16\""));
        type(drawer + "\n\n# Shelf spacing\n\nwidth = 46\"\nallowance = 3 1/2\"\nspacing = (width "
                      "- allowance) / 3");
        QTRY_COMPARE(value(), "14 1/6\"");
        QTRY_COMPARE(pad.detail()["mark"].toString(), "14 3/16\"");
        QTest::qWait(100);
        auto ruler = item("ruler");
        QVERIFY(ruler);
        auto verifyRuler = [&]() {
            double origin = ruler->property("origin").toDouble(),
                   scale = ruler->property("scaleInches").toDouble();
            QVERIFY(scale > 0);
            QVERIFY(qAbs(origin + scale / 6 - ruler->property("exactX").toDouble()) < 0.01);
            QVERIFY(qAbs(origin + 3 * scale / 16 - ruler->width() / 2) < 0.01);
        };
        verifyRuler();
        if (visual::enabled()) {
            editor->forceActiveFocus();
            QTRY_VERIFY(editor->hasActiveFocus());
            visual::capture(window, pad, "desktop");
        }
        if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
            QVERIFY(window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT")));
        window->setProperty("theme", 2);
        window->resize(510, 720);
        QTest::qWait(100);
        verifyRuler();
        if (visual::enabled())
            visual::capture(window, pad, "narrow");
        if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
            QVERIFY(
                window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") + ".narrow.png"));
        window->resize(1180, 780);
        QTest::qWait(120);
        if (visual::enabled())
            visual::capture(window, pad, "dark");
        if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
            QVERIFY(
                window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") + ".dark.png"));
        click("mode1");
        QTRY_COMPARE(pad.detail()["mark"].toString(), "14 1/8\"");
        click("mode2");
        QTRY_COMPARE(pad.detail()["mark"].toString(), "14 3/16\"");
        click("mode0");
        click("precision32");
        QTRY_COMPARE(pad.detail()["mark"].toString(), "14 5/32\"");
        QCOMPARE(value(), "14 1/6\"");
        editor->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QTest::keyClick(window, Qt::Key_2);
        QTRY_COMPARE(value(), "2");
        window->resize(510, 720);
        QTest::qWait(100);
        QVERIFY(item("editor")->width() > 200);
        QString many;
        for (int i = 0; i < 1000; ++i)
            many += QString::number(i) + " in\n";
        type(many + "10000 in");
        QTRY_COMPARE(value(), "10000\"");
        QTRY_VERIFY(item("row1000"));
        auto last = item("row1000");
        QTRY_COMPARE(last->property("text").toString(), "10000\"");
        QVERIFY(last->mapToScene(QPointF(0, 0)).y() < window->height() / 2);
        click("row999");
        QTRY_COMPARE(value(), "999\"");
        type(many + "1 in");
        type(many + "9 in");
        type("1 in + 1 s\n3+4");
        QTRY_COMPARE(value(), "7");
        QTRY_VERIFY(!pad.busy());
        QCOMPARE(pad.rows().size(), 2);
        QVERIFY(pad.rows()[0].toMap()["error"].toBool());
        type("1 in / 3");
        QTRY_COMPARE(value(), "1/3\"");
        pad.convert("decimal-in");
        QVERIFY(value().contains("…"));
        type("1 in / 0");
        QTRY_VERIFY(pad.detail().contains("error"));
        type("2+3");
        QTRY_COMPARE(value(), "5");
        type("5 ft to cm");
        QTRY_COMPARE(value(), "152.4 cm");
        auto lengthFile = QUrl::fromLocalFile(dir.filePath("length.thickmarks"));
        QVERIFY(pad.files.save(lengthFile));
        pad.convert("in");
        QCOMPARE(value(), "60\"");
        pad.files.open(lengthFile);
        QTRY_COMPARE(value(), "152.4 cm");
        pad.convert("in");
        type("5 ft to mm");
        QTRY_COMPARE(value(), "1524 mm");
        window->resize(900, 700);
        window->setProperty("divisions", 64);
        type("10 1/2 in");
        QTRY_COMPARE(value(), "10 1/2\"");
        QTRY_VERIFY(ruler->width() < 350);
        for (double zoom : {1.0, 1.6}) {
            ruler->setProperty("zoom", zoom);
            auto origin = ruler->property("origin").toDouble();
            auto scale = ruler->property("scaleInches").toDouble();
            QVERIFY(origin >= 20);
            QVERIFY(origin + scale <= ruler->width() - 20);
        }
    }
#ifdef THICKMARKS_SKETCH
    void inkCandidates() {
        InkResult noWords;
        QVERIFY(noWords.phrase().empty());
        noWords.message = "No recognizer";
        QVERIFY(noWords.installed.empty());
        QVERIFY(noWords.phrase().empty());
        InkResult split;
        split.words = {{10, 20, 50, 30, {"Drawr", "Drawer"}},
                       { 70,
                         20,
                         45,
                         30,
                         {"front", "Front"} }};
        QCOMPARE(split.phrase(), "Drawr front");
        QCOMPARE(split.words.front().candidates.at(1), "Drawer");
    }
    void inkJourney() {
        QTemporaryDir dir;
        Pad pad(dir.path());
        auto& files = pad.files;
        auto& grid = files.grid;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("pad", &pad);
        engine.rootContext()->setContextProperty("files", &files);
        engine.load(QUrl::fromLocalFile(QStringLiteral(QML_MAIN)));
        QVERIFY(!engine.rootObjects().empty());
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        window->resize(1180, 780);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        grid.add(true);
        auto put = [&](QString address, QString source) {
            grid.go(address);
            grid.commit(source);
        };
        put("A2", "Cabinet width");
        put("B2", "14 3/16 in");
        put("A4", "Plywood");
        put("B4", "3/4 in");
        put("A6", "Drawer front");
        put("B6", "=B2-2*B4");
        auto sheetId = QString::fromStdString(grid.active().info.id);
        QSignalSpy painted(window, &QQuickWindow::frameSwapped);
        window->update();
        QTRY_VERIFY(!painted.empty());
        auto newTab = find(window->contentItem(), "newTab");
        QVERIFY(newTab);
        QTest::mouseClick(window, Qt::LeftButton, {},
                          newTab->mapToScene(newTab->boundingRect().center()).toPoint());
        QTRY_VERIFY(find(window->contentItem(), "newSketch"));
        auto newSketch = find(window->contentItem(), "newSketch");
        QTRY_VERIFY(newSketch->isVisible() && newSketch->width() > 0);
        QTest::qWait(100);
        QTest::mouseClick(window, Qt::LeftButton, {},
                          newSketch->mapToScene(newSketch->boundingRect().center()).toPoint());
        QTRY_VERIFY(grid.hasSketch());
        QVERIFY(grid.hasSketch() && !grid.isSheet());
        grid.rename("Notes");
        grid.arrange(sheetId, false);
        QVERIFY(grid.isSheet() && grid.hasSketch());
        QCOMPARE(grid.tabs().size(), 2);
        auto* bridge = qobject_cast<SketchBridge*>(grid.sketchBridge());
        QVERIFY(bridge && bridge->available());
        QSignalSpy start(bridge, &SketchBridge::opened);
        QTRY_VERIFY_WITH_TIMEOUT(find(window->contentItem(), "inkWeb"), 4000);
        auto view = find(window->contentItem(), "inkWeb");
        auto local = [&](int x, int y) { return view->mapToScene(QPointF(x, y)).toPoint(); };
        auto shot = [&](QString name) {
            if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
                window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") + "." + name +
                                          ".png");
        };
        auto click = [&](int x, int y) {
            QTest::mouseClick(window, Qt::LeftButton, {}, local(x, y));
            QTest::qWait(100);
        };
        auto stroke = [&](QList<QPoint> points) {
            QTest::mousePress(window, Qt::LeftButton, {},
                              local(points.front().x(), points.front().y()));
            QTest::qWait(25);
            for (auto p : points) {
                QTest::mouseMove(window, local(p.x(), p.y()));
                QTest::qWait(62);
            }
            QTest::mouseRelease(window, Qt::LeftButton, {},
                                local(points.back().x(), points.back().y()));
            QTest::qWait(85);
        };
        QTest::qWait(1700);
        shot("ready");
        QTRY_VERIFY_WITH_TIMEOUT(start.size() > 0, 4000);
        click(138, 20);
        stroke({{237, 194},
                {250, 194},
                {405, 193},
                {610, 195},
                {640, 195},
                {640, 210},
                {641, 370},
                {638, 440},
                {638, 454},
                {620, 454},
                {409, 451},
                {250, 453},
                {236, 453},
                {236, 440},
                {236, 286},
                {237, 200},
                {237, 194}});
        shot("ink");
        auto scene = [&] {
            return QJsonDocument::fromJson(QByteArray::fromStdString(grid.drawing().scene))
                .object();
        };
        QTRY_COMPARE(scene()["order"].toArray().size(), 1);
        auto first = scene()["elements"].toArray()[0].toObject();
        QVERIFY(first["points"].toArray().size() > 2);
        QCOMPARE(first["id"], scene()["order"].toArray()[0]);
        QFile fixture(QFINDTESTDATA("cabinet-ink.json"));
        QVERIFY(fixture.open(QIODevice::ReadOnly));
        for (auto line : QJsonDocument::fromJson(fixture.readAll()).array()) {
            QList<QPoint> points;
            for (auto sample : line.toArray()) {
                auto p = sample.toArray();
                points << QPoint(260 + qRound(p[0].toDouble() * 0.81),
                                 245 + qRound(p[1].toDouble() * 0.81));
            }
            stroke(points);
        }
        stroke({{260, 395},
                {261, 355},
                {276, 355},
                {283, 360},
                {284, 369},
                {277, 376},
                {262, 376},
                {287, 396}});
        stroke({{310, 377},
                {305, 372},
                {297, 374},
                {294, 380},
                {294, 391},
                {301, 394},
                {308, 387},
                {310, 371},
                {310, 395}});
        stroke({{322, 373}, {322, 382}, {322, 395}});
        stroke({{322, 360}, {323, 361}});
        stroke({{334, 354}, {334, 375}, {334, 395}});
        QTRY_COMPARE(scene()["order"].toArray().size(), 19);
        if (qEnvironmentVariableIsSet("THICKMARKS_NEW_SKETCH_SAMPLE")) {
            QFile sample(qEnvironmentVariable("THICKMARKS_NEW_SKETCH_SAMPLE"));
            QVERIFY(sample.open(QIODevice::WriteOnly | QIODevice::NewOnly));
            auto example = Project::read(grid.book.project.archive());
            example.moveTab(1, 0);
            auto bytes = example.archive();
            QCOMPARE(sample.write(bytes.data(), bytes.size()), qint64(bytes.size()));
        }
        const auto snapshot = scene();
        QSignalSpy words(bridge, &SketchBridge::result);
        auto circle = [&](int x1, int y1, int x2, int y2) {
            click(45, 21);
            QTest::mousePress(window, Qt::LeftButton, {}, local(x1, y1));
            QTest::qWait(60);
            auto previous = local(x1, y1);
            for (auto p : {local(x2, y1), local(x2, y2), local(x1, y2), local(x1, y1)}) {
                for (int i = 1; i <= 6; ++i) {
                    QTest::mouseMove(window, previous + (p - previous) * i / 6);
                    QTest::qWait(36);
                }
                previous = p;
                QTest::qWait(55);
            }
            shot("polygon");
            QTest::mouseRelease(window, Qt::LeftButton, {}, local(x1, y1));
            QTest::qWait(250);
        };
        circle(70, 220, 150, 280);
        QCOMPARE(words.size(), 0);
        QCOMPARE(scene(), snapshot);
        circle(248, 221, 540, 311);
        shot("lasso");
        QVERIFY(words.size() || words.wait(5000));
        auto answer = QJsonDocument::fromJson(words[0][1].toString().toUtf8()).object();
        QVERIFY(!answer["text"].toString().isEmpty() || !answer["note"].toString().isEmpty());
        QCOMPARE(scene(), snapshot);
        QTest::qWait(350);
        shot("review");
        auto js = [&](QString code) {
            engine.globalObject().setProperty("inkTest", QJSValue::UndefinedValue);
            auto callback = engine.evaluate("(function(value){inkTest=String(value)})");
            QMetaObject::invokeMethod(view, "runJavaScript", Q_ARG(QString, code),
                                      Q_ARG(QJSValue, callback));
            for (int i = 0; i < 100 && engine.globalObject().property("inkTest").isUndefined(); i++)
                QTest::qWait(10);
            return engine.globalObject().property("inkTest").toString();
        };
        QCOMPARE(js("document.querySelector('#status').textContent.split(' ')[0]"), "13");
        const int request = words.front().front().toInt();
        emit bridge->result(request,
                            R"({"text":"","words":[],"note":"No recognizer. Type a label."})");
        QTRY_VERIFY(js("document.getElementById('hint').textContent").startsWith("No recognizer"));
        js("document.getElementById('phrase').value='Drawr front';"
           "document.getElementById('phrase').dispatchEvent(new Event('input'))");
        emit bridge->result(request, R"({"text":"late","words":[]})");
        emit bridge->result(99999, R"({"text":"stale","words":[]})");
        QCOMPARE(js("document.getElementById('phrase').value"), "Drawr front");
        js("document.getElementById('phrase').value='Drawer front';"
           "document.getElementById('phrase').dispatchEvent(new Event('input'));"
           "document.getElementById('pick').click()");
        auto table = find(window->contentItem(), "sheetTable");
        QTRY_VERIFY(table && table->isVisible() && table->width() > 230);
        QTest::qWait(450);
        shot("split");
        QTest::mouseClick(window, Qt::LeftButton, {},
                          table->mapToScene(QPointF(185, 190)).toPoint());
        QTRY_COMPARE(grid.info()["address"].toString(), "B6");
        QTRY_COMPARE(js("document.getElementById('target').value"), "B6");
        QTRY_COMPARE(js("document.getElementById('bind').disabled"), "false");
        js("document.getElementById('bind').click()");
        auto links = [&] { return grid.drawing().bindings; };
        QTRY_COMPARE(links().size(), 1u);
        QCOMPARE(links().front().label, "Drawer front");
        QCOMPARE(grid.active().sheet->raw({5, 1}), "=B2-2*B4");
        auto overlay = [&] { return js("document.getElementById('values').textContent"); };
        QTRY_COMPARE(overlay(), "12 11/16\"");
        QTest::qWait(200);
        shot("bound");
        put("B2", "15 in");
        QTRY_COMPARE(overlay(), "13 1/2\"");
        grid.history(false);
        QTRY_COMPARE(overlay(), "12 11/16\"");
        QCOMPARE(scene(), snapshot);
        QCOMPARE(bridge->recognitionRequests(), 1u);
        auto key = start[0][0].toString();
        QVERIFY(bridge->unlink(key, QString::fromStdString(links().front().id)).isEmpty());
        QTRY_COMPARE(overlay(), "");
        QCOMPARE(grid.active().sheet->raw({5, 1}), "=B2-2*B4");
        QCOMPARE(scene(), snapshot);
        grid.history(false);
        QTRY_COMPARE(overlay(), "12 11/16\"");
        circle(247, 333, 350, 412);
        QTRY_COMPARE(js("document.getElementById('review').hidden"), "false");
        js("document.getElementById('mode').selectedIndex=1;document.getElementById('mode')."
           "dispatchEvent(new Event('change'))");
        QTRY_COMPARE(js("document.getElementById('target').value"), "A7,B7");
        js("document.getElementById('phrase').value='Rail';document.getElementById('bind').click("
           ")");
        QTRY_COMPARE(links().size(), 2u);
        QCOMPARE(grid.active().sheet->raw({6, 0}), "Rail");
        QCOMPARE(grid.active().sheet->raw({6, 1}), "");
        QCOMPARE(grid.info()["address"].toString(), "B7");
        grid.commit("7 in");
        QTRY_VERIFY(overlay().contains("7 in"));
        QTest::qWait(250);
        shot("created");
        grid.history(false);
        grid.history(false);
        QCOMPARE(links().size(), 1u);
        QCOMPARE(grid.active().sheet->raw({6, 0}), "");
        grid.history(true);
        grid.history(true);
        QCOMPARE(links().size(), 2u);
        auto rail = links().back();
        const auto firstStroke = QString::fromStdString(rail.strokes.front());
        auto link = [&](QString label, QString target, bool create, QString id = QString()) {
            QJsonArray strokes;
            for (auto& v : rail.strokes)
                strokes.append(QString::fromStdString(v));
            QJsonObject request{{"id", id},
                                {"create", create},
                                {"label", label},
                                {"target", target},
                                { "strokes",
                                  strokes }};
            return bridge->linkCell(key, QString::fromUtf8(QJsonDocument(request).toJson()));
        };
        QVERIFY(!link("Busy", "A6,B6", true).isEmpty());
        QVERIFY(!link("=1+1", "A8,B8", true).isEmpty());
        QVERIFY(!bridge->scene(key, "{}"));
        QVERIFY(!bridge->scene(key, R"({"elements":[],"order":["bad"]})"));
        QCOMPARE(links().size(), 2u);
        grid.go("B6");
        grid.alias("DrawerSpan");
        QVERIFY(
            link("Drawer front", "DrawerSpan", false, QString::fromStdString(rail.id)).isEmpty());
        QTRY_COMPARE(overlay().count("12 11/16"), 2);
        grid.history(false);
        grid.formatCells("decimal-in", 16, 0, false);
        QTRY_VERIFY(overlay().contains("12.6875"));
        grid.history(false);
        grid.rename("Cabinet");
        grid.go("B6");
        grid.action("insertrow");
        QTRY_VERIFY(overlay().contains("12 11/16"));
        QCOMPARE(grid.active().sheet->raw({6, 1}), "=B2-2*B4");
        grid.go("B7");
        grid.action("deleterow");
        QTRY_VERIFY(overlay().contains("#REF!"));
        grid.history(false);
        grid.history(false);
        put("B2", "=1/0");
        QTRY_VERIFY(overlay().contains("#DIV/0!"));
        grid.history(false);
        QTRY_VERIFY(overlay().contains("12 11/16"));
        bool flushed = false;
        bridge->flush([&] { flushed = true; });
        QTRY_VERIFY(flushed);
        auto url = QUrl::fromLocalFile(dir.filePath("Desk.thickmarks"));
        QVERIFY(files.save(url));
        auto id = grid.sketchId();
        auto before = scene();
        auto prior = links();
        files.open(url);
        QVERIFY(!files.dirty());
        QVERIFY(!bridge->scene(key, R"({"elements":[],"order":[]})"));
        grid.activate(1);
        QTest::qWait(80);
        QVERIFY(grid.hasSketch() && grid.isSheet());
        QTRY_VERIFY(find(window->contentItem(), "inkWeb"));
        view = find(window->contentItem(), "inkWeb");
        QTRY_VERIFY_WITH_TIMEOUT(start.size() > 1, 5000);
        QCOMPARE(grid.sketchId(), id);
        QCOMPARE(links()[0].id, prior[0].id);
        QCOMPARE(links()[1].id, prior[1].id);
        QTRY_VERIFY(overlay().contains("12 11/16"));
        QCOMPARE(scene()["order"], before["order"]);
        QVERIFY(!files.dirty());
        QCOMPARE(js(R"(document.getElementById('only').click();
            document.querySelector('canvas').dispatchEvent(new PointerEvent('pointerdown',
              {pointerType:'touch',pointerId:19,cancelable:true,bubbles:true})))"),
                 "false");
        QCOMPARE(js(R"(document.getElementById('lasso').click();
            document.getElementById('loop').dispatchEvent(new PointerEvent('pointerdown',
              {pointerType:'touch',pointerId:21,cancelable:true,bubbles:true})))"),
                 "false");
        js("window.dispatchEvent(new KeyboardEvent('keydown',{key:'Escape'}))");
        QCOMPARE(js("document.getElementById('review').hidden"), "true");
        auto coordinate = [&](QString aggregation, QString property) {
            return js("Math." + aggregation +
                      "(...Array.from(document.querySelectorAll('#values span'),"
                      "e=>parseFloat(e.style." +
                      property + ")))")
                .toDouble();
        };
        auto left = [&] { return coordinate("max", "left"); };
        const auto startX = left();
        const auto gap = startX - coordinate("min", "left");
        js(R"(document.getElementById('pan').click();
            for(const [type,x] of [['pointerdown',100],['pointermove',124],['pointerup',124]])
                document.querySelector('canvas').dispatchEvent(new PointerEvent(type,
                {pointerType:'touch',pointerId:8,clientX:x,clientY:310,cancelable:true,bubbles:true})))");
        QTRY_VERIFY(std::abs(left() - startX - 24) < 1);
        js(R"(document.getElementById('only').click();
            document.elementFromPoint(300,260).dispatchEvent(new WheelEvent('wheel',
              {clientX:300,clientY:260,ctrlKey:true,deltaY:-70,bubbles:true,cancelable:true})))");
        auto scale = [&] {
            return js("parseFloat(document.querySelector('#values span').style.fontSize)/18")
                .toDouble();
        };
        QTRY_VERIFY(scale() > 1.01);
        // Both measurements share a camera. Their separation scales independently
        // of the zoom center. Loop back from viewport to the same scene strokes.
        QVERIFY(std::abs(left() - coordinate("min", "left") - gap * scale()) < 2);
        const int right = qRound(left());
        const int middle = qRound(coordinate("min", "top"));
        circle(right - qRound(300 * scale()), middle - qRound(37 * scale()), right,
               middle + qRound(37 * scale()));
        QTRY_COMPARE(js("document.getElementById('bind')?.textContent"), "Rebind");
        js("document.getElementById('cancel').click()");
        QCOMPARE(bridge->recognitionRequests(), 2u);
        QCOMPARE(scene()["order"], before["order"]);
        QVERIFY(!files.dirty());
        // A cancelled worker may finish, but must never publish to the next review.
        auto latest = start.last()[0].toString();
        auto sample = QStringLiteral(R"([{"id":"%1","points":[[0,0],[30,40]]}])").arg(firstStroke);
        int count = words.size();
        bridge->recognize(latest, 42, sample);
        bridge->cancel(latest);
        bridge->recognize(latest, 43, sample);
        QSignalSpy mounted(bridge, &SketchBridge::canvasReady);
        grid.arrange(QString::fromStdString(id), true);
        QVERIFY(grid.hasSketch() && !grid.isSheet());
        QTRY_VERIFY_WITH_TIMEOUT(!mounted.empty(), 10000);
        QTRY_VERIFY(overlay().contains("12 11/16"));
        QVERIFY(bridge->preview(start.last()[0].toString(), "B6", false)["needsSheet"].toBool());
        grid.activate(0);
        QTest::qWait(250);
        QCOMPARE(words.size(), count);
    }
#endif
    void projectJourney() {
        QTemporaryDir dir;
        Pad pad(dir.path());
        auto& files = pad.files;
        auto& grid = files.grid;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("pad", &pad);
        engine.rootContext()->setContextProperty("files", &files);
        engine.load(QUrl::fromLocalFile(QStringLiteral(QML_MAIN)));
        QVERIFY(!engine.rootObjects().empty());
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        window->resize(1180, 780);
        window->setProperty("theme", 1);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto item = [&](QString name) { return find(window->contentItem(), name); };
        auto click = [&](QString name) {
            QTRY_VERIFY(item(name) && item(name)->isVisible());
            auto button = item(name);
            QTest::mouseClick(window, Qt::LeftButton, {},
                              button->mapToScene(button->boundingRect().center()).toPoint());
            QTest::qWait(35);
        };
        auto shot = [&](QString name) {
            QTest::qWait(100);
            if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
                QVERIFY(window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") + "." +
                                                  name + ".png"));
        };
        auto path = dir.filePath("Workbench.thickmarks");
        auto url = QUrl::fromLocalFile(path);
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        auto bytes = workbench().archive();
        QCOMPARE(f.write(bytes.data(), bytes.size()), qint64(bytes.size()));
        f.close();
        files.open(url);
        QCOMPARE(grid.tabs().size(), 5);
        QTRY_VERIFY(!pad.busy());
        QCOMPARE(pad.detail()["value"].toString(), "22\"");
        shot("project");
        click("tab1");
        QVERIFY(!files.dirty());
        grid.go("CabinetDepth");
        grid.commit("25 in");
        click("tab2");
        grid.go("C3");
        QCOMPARE(grid.info()["result"].toString(), "11 11/16\"");
        shot("grid");
        click("measure");
        shot("inspector");
        grid.setView(0);
        shot("ready");
        grid.stepCounter(1, 6, 1);
        const Cell firstCounter{grid.active().info.id, {1, 6}};
        QCOMPARE(grid.book.display(firstCounter), std::string("1"));
        for (int i = 1; i < 4; ++i) {
            click("plus0");
            QCOMPARE(grid.book.display(firstCounter), std::to_string(i + 1));
        }
        QCOMPARE(grid.book.source(firstCounter), std::string("=COUNTER(F2)"));
        shot("cuts");
        click("tab1");
        grid.go("CabinetDepth");
        grid.commit("23 1/2 in");
        click("tab2");
        grid.setView(0);
        auto first = [&] { return grid.workshop()["items"].toList().value(0).toMap(); };
        QVERIFY(first()["warning"].toString().contains("23\""));
        shot("review");
        auto row = first()["id"].toString();
        grid.itemAction(row, "retain");
        QVERIFY(first()["warning"].toString().isEmpty());
        grid.history(false);
        QVERIFY(!first()["warning"].toString().isEmpty());
        QVERIFY(files.save(url));
        files.create();
        files.open(url);
        grid.activate(2);
        grid.setView(0);
        QCOMPARE(first()["done"].toInt(), 4);
        QVERIFY(!first()["warning"].toString().isEmpty());
        window->resize(510, 640);
        window->setProperty("theme", 2);
        shot("small");
        grid.activate(4);
        grid.setView(0);
        window->resize(1080, 740);
        shot("checklist");
        click("task0");
        QCOMPARE(grid.active().sheet->raw({1, 2}), std::string("FALSE"));
        grid.setView(-1);
        window->resize(480, 580);
        shot("smallgrid");
        files.discard();
    }
    void workshop() {
        Project p;
        auto& d = p.add("Parts", true,
                        "Part,Length,Completed,Quantity\nTop,1 ft,0,4\nDrawer side,12 "
                        "in,0,6\nDrawer back,10 in,0,6");
        Grid g;
        g.load(std::move(p), false);
        g.mapView("Workshop", "cutlist",
                  {{"label", 0}, {"length", 1}, {"completed", 2}, {"quantity", 3}}, true, false);
        g.options("label", false, "Drawer");
        auto list = g.workshop()["items"].toList();
        QCOMPARE(list.size(), 2);
        QCOMPARE(list.front().toMap()["label"].toString(), "Drawer back");
        g.itemAction(list.front().toMap()["id"].toString(), "plus");
        QCOMPARE(g.active().sheet->raw({3, 2}), std::string("1"));
        QCOMPARE(g.active().sheet->raw({1, 2}), std::string("0"));
        g.history(false);
        QCOMPARE(g.active().sheet->raw({3, 2}), std::string("0"));
    }
    void checklist() {
        Project p;
        p.add("Assembly", true,
              "Task,Quantity,Completed,Notes\nGlue,,FALSE,Wait\nDrill,24,8,\nVerify,1,=1,\nBroken,"
              "2.5,0,");
        Grid g;
        g.load(std::move(p), true);
        g.mapView("Bench", "checklist",
                  {{"label", 0}, {"quantity", 1}, {"completed", 2}, {"notes", 3}}, true, false);
        auto items = [&] { return g.workshop()["items"].toList(); };
        auto key = [&](int i) { return items().at(i).toMap()["id"].toString(); };
        auto glue = key(0), drill = key(1);
        QCOMPARE(items()[0].toMap()["requiredCount"].toInt(), 1);
        QVERIFY(items()[2].toMap()["computed"].toBool());
        QVERIFY(!items()[3].toMap()["error"].toString().isEmpty());
        g.itemAction(glue, "all");
        QCOMPARE(g.active().sheet->raw({1, 2}), std::string("TRUE"));
        g.options("", true, "Drill");
        QCOMPARE(items().size(), 1);
        g.itemAction(drill, "plus");
        QCOMPARE(g.active().sheet->raw({2, 2}), std::string("9"));
        g.history(false);
        g.history(true);
        g.options("", false, "");
        g.itemAction(drill, "up");
        g.editItem(glue, "notes", "Allow drying");
        g.load(Project::read(g.book.project.archive()), true);
        g.setView(0);
        QCOMPARE(key(0), drill);
        QCOMPARE(items()[1].toMap()["notes"].toString(), "Allow drying");
        g.select(2, 2);
        g.commit("12");
        QCOMPARE(items()[0].toMap()["done"].toInt(), 12);
        g.options("", false, "absent");
        QVERIFY(items().empty());
    }
    void combinedTabs() {
        QTemporaryDir dir;
        Pad pad(dir.path());
        auto& files = pad.files;
        auto& g = files.grid;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("pad", &pad);
        engine.rootContext()->setContextProperty("files", &files);
        engine.load(QUrl::fromLocalFile(QStringLiteral(QML_MAIN)));
        QVERIFY(!engine.rootObjects().empty());
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        window->resize(1180, 780);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto editor = find(window->contentItem(), "editor");
        auto padId = QString::fromStdString(g.active().info.id);
        editor->setProperty("text", "Wood.A1 - 2 in");
        g.add(true);
        g.rename("Wood");
        g.commit("15 in");
        auto dialog = window->findChild<QObject*>("arrangeDialog");
        QVERIFY(dialog);
        auto click = [&](QString name) {
            if (name == "combine")
                QTRY_VERIFY(!dialog->property("visible").toBool());
            else
                QTRY_VERIFY(dialog->property("opened").toBool());
            QTRY_VERIFY(find(window->contentItem(), name));
            auto button = find(window->contentItem(), name);
            QTRY_VERIFY(button->isVisible() && button->isEnabled() && button->width() > 0 &&
                        button->height() > 0);
            // The popup delegates can still move as the layout settles after
            // opening. Activate the actual control without caching a scene point.
            if (name != "combine") {
                QVERIFY(QMetaObject::invokeMethod(button, "click"));
                QTRY_VERIFY(!dialog->property("visible").toBool());
                return;
            }
            QTest::mouseClick(window, Qt::LeftButton, {},
                              button->mapToScene(button->boundingRect().center()).toPoint());
        };
        click("combine");
        click("combineScratchpad");
        QTRY_COMPARE(g.tabs().size(), 1);
        QVERIFY(g.isSheet() && g.hasPad());
        QTRY_VERIFY(editor->isVisible() && editor->width() > 100);
        QTRY_VERIFY(!pad.busy());
        QCOMPARE(pad.detail()["value"].toString(), "13\"");
        g.commit("16 in");
        QTRY_VERIFY(!pad.busy());
        QCOMPARE(pad.detail()["value"].toString(), "14\"");
        editor->setProperty("text", "Wood.A1 - 3 in");
        QCOMPARE(g.active().sheet->raw({0, 0}), "16 in");
        g.rename("Stock");
        QCOMPARE(editor->property("text").toString(), "Stock.A1 - 3 in");
        auto dest = QUrl::fromLocalFile(dir.filePath("Together.thickmarks"));
        QVERIFY(files.save(dest));
        click("combine");
        click("separateScratchpad");
        QTRY_VERIFY(!g.isSheet() && g.hasPad());
        QCOMPARE(QString::fromStdString(g.active().info.id), padId);
        QCOMPARE(g.tabs().size(), 2);
        g.history(false);
        QCOMPARE(g.tabs().size(), 2);
        QCOMPARE(editor->property("text").toString(), "Wood.A1 - 3 in");
        files.open(dest);
        QVERIFY(g.isSheet() && g.hasPad() && !files.dirty());
        QCOMPARE(g.tabs().size(), 1);
        QCOMPARE(g.padDocument()->text, "Stock.A1 - 3 in");
        auto sample = QFileInfo(QStringLiteral(QML_MAIN))
                          .dir()
                          .absoluteFilePath("../../examples/DrawerSketch.thickmarks");
        files.open(QUrl::fromLocalFile(sample));
        QVERIFY(g.isSheet() && g.hasSketch() && !g.hasPad());
        QVERIFY(g.active().meta.views.empty());
        QVERIFY(g.tabs().front().contains("Notes"));
        auto scene = g.drawing().scene;
        QVERIFY(scene.size() > 100);
        auto other = QString::fromStdString(g.book.project.documents[1].info.id);
        g.arrange(other, false);
        QVERIFY(g.hasPad() && g.hasSketch() && g.isSheet());
        QTRY_VERIFY(editor->isVisible() && editor->height() > 50);
        editor->setProperty("text", "'Sheet 1'.B6 + 1 in");
        QTRY_VERIFY(!pad.busy());
        QCOMPARE(pad.detail()["value"].toString(), "13 11/16\"");
        g.go("B2");
        g.commit("15 in");
        QTRY_VERIFY(!pad.busy());
        QCOMPARE(pad.detail()["value"].toString(), "14 1/2\"");
        QTest::qWait(1200);
        if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
            window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") + ".combined.png");
        files.recover();
        files.restore();
        QVERIFY(g.hasPad() && g.hasSketch() && g.isSheet());
        QCOMPARE(g.drawing().scene, scene);
        QCOMPARE(g.padDocument()->text, "'Sheet 1'.B6 + 1 in");
    }
    void spreadsheetCounters() {
        QTemporaryDir dir;
        Pad pad(dir.path());
        auto& g = pad.files.grid;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("pad", &pad);
        engine.rootContext()->setContextProperty("files", &pad.files);
        engine.load(QUrl::fromLocalFile(QStringLiteral(QML_MAIN)));
        QVERIFY(!engine.rootObjects().empty());
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        g.add(true);
        QTRY_VERIFY(find(window->contentItem(), "gridSurface"));
        g.commit("Maple");
        g.go("B1");
        g.commit("=COUNTER(6)");
        g.go("C1");
        g.commit("=COUNTER_REMAINING(B1)");
        auto click = [&](QString name) {
            QTRY_VERIFY(find(window->contentItem(), name));
            auto button = find(window->contentItem(), name);
            QTRY_VERIFY(button->isVisible() && button->isEnabled() && button->width() > 0);
            QTest::mouseClick(window, Qt::LeftButton, {},
                              button->mapToScene(button->boundingRect().center()).toPoint());
        };
        click("increase0_1");
        QTRY_COMPARE(g.info()["result"].toString(), "1");
        QCOMPARE(g.info()["source"].toString(), "=COUNTER(6)");
        QTest::keyClick(window, Qt::Key_Space);
        QCOMPARE(g.data(g.index(0, 2), Qt::DisplayRole).toString(), "4");
        if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
            window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") + ".counter.png");
        click("decrease0_1");
        QCOMPARE(g.info()["result"].toString(), "1");
        click("reset0_1");
        QCOMPARE(g.info()["result"].toString(), "0");
        g.history(false);
        QCOMPARE(g.info()["result"].toString(), "1");
        g.history(true);
        QCOMPARE(g.info()["result"].toString(), "0");
        g.go("B2");
        g.commit("=COUNTER(10)");
        g.go("A2");
        g.commit("Birch");
        g.action("sort");
        g.stepCounter(0, 1, 1);
        QCOMPARE(g.info()["address"].toString(), "B2");
        QCOMPARE(g.info()["result"].toString(), "1");
    }
    void tableWorkflow() {
        QTemporaryDir dir;
        Pad pad(dir.path());
        auto& files = pad.files;
        auto& g = files.grid;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("pad", &pad);
        engine.rootContext()->setContextProperty("files", &files);
        engine.load(QUrl::fromLocalFile(QStringLiteral(QML_MAIN)));
        QVERIFY(!engine.rootObjects().empty());
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        window->resize(1120, 700);
        window->setProperty("theme", 1);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        g.add(true);
        QTRY_VERIFY(find(window->contentItem(), "gridSurface"));
        auto surface = find(window->contentItem(), "gridSurface");
        QTRY_VERIFY(surface->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_2);
        QTest::keyClick(window, Qt::Key_Tab);
        QTRY_COMPARE(g.info()["address"].toString(), "B1");
        QCOMPARE(g.data(g.index(0, 0), Qt::DisplayRole).toString(), "2");
        g.commit("=A1*2");
        QCOMPARE(g.info()["result"].toString(), "4");
        QTest::keyClick(window, Qt::Key_F2);
        QTRY_VERIFY(find(window->contentItem(), "cellEditor")->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::keyClick(window, Qt::Key_Left, Qt::ShiftModifier);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(g.active().sheet->raw({1, 1}), std::string("=A2*2"));
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(g.active().sheet->raw({1, 1}).empty());
        QTest::keyClick(window, Qt::Key_Y, Qt::ControlModifier);
        QCOMPARE(g.active().sheet->raw({1, 1}), std::string("=A2*2"));
        g.rename("Parameters");
        g.select(0, 0);
        g.commit("22\"");
        g.alias("Depth");
        g.formatCells("mm", 16, 0, false);
        QCOMPARE(g.info()["source"].toString(), "22\"");
        g.select(1, 0);
        g.commit("11 11/16\"");
        g.select(2, 0);
        g.commit("280 mm");
        QVERIFY(g.evaluatedCsv().contains("11.6875"));
        QVERIFY(!g.evaluatedCsv().contains("…"));
        g.activate(0);
        auto editor = find(window->contentItem(), "editor");
        editor->setProperty("text", "Parameters.Depth - 2 in");
        QTRY_VERIFY(!pad.busy());
        QCOMPARE(pad.detail()["value"].toString(), "20\"");
        auto dest = QUrl::fromLocalFile(dir.filePath("工房.thickmarks"));
        QVERIFY(files.save(dest));
        g.activate(1);
        g.commit("14 in");
        files.recover();
        files.restore();
        QVERIFY(files.dirty());
        g.activate(1);
        QCOMPARE(g.info()["source"].toString(), "14 in");
        files.open(dest);
        g.activate(1);
        QCOMPARE(g.info()["source"].toString(), "22\"");
        QFile csv(dir.filePath("Stock.csv"));
        QVERIFY(csv.open(QIODevice::WriteOnly));
        csv.write("001,=1+2\n");
        csv.close();
        files.open(QUrl::fromLocalFile(csv.fileName()));
        g.select(0, 1);
        QCOMPARE(g.info()["result"].toString(), "=1+2");
        g.action("formulas");
        QCOMPARE(g.info()["result"].toString(), "3");
        files.projectCopy(QUrl::fromLocalFile(dir.filePath("Stock.thickmarks")));
        QVERIFY(csv.open(QIODevice::ReadOnly));
        QCOMPARE(csv.readAll(), "001,=1+2\n");
    }
    void variablePicker() {
        QTemporaryDir dir;
        Pad pad(dir.path());
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("pad", &pad);
        engine.rootContext()->setContextProperty("files", &pad.files);
        engine.load(QUrl::fromLocalFile(QStringLiteral(QML_MAIN)));
        QVERIFY(!engine.rootObjects().empty());
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(800, 700);
        if (visual::enabled())
            window->setProperty("theme", 2);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto item = [&](QString name) { return find(window->contentItem(), name); };
        auto editor = item("editor");
        auto picker = window->findChild<QObject*>("variablePicker");
        auto panel = window->findChild<QObject*>("shortcutSettings");
        QVERIFY(editor && picker && panel);
        auto type = [&](QString source, int cursor = -1) {
            editor->setProperty("text", source);
            editor->setProperty("cursorPosition", cursor < 0 ? source.size() : cursor);
            editor->forceActiveFocus();
        };
        auto trigger = [&] {
#ifdef Q_OS_MACOS
            QTest::keyClick(window, Qt::Key_I, Qt::ControlModifier | Qt::ShiftModifier);
#else
            QTest::keyClick(window, Qt::Key_Space, Qt::ControlModifier);
#endif
        };
        QString scope = "width=2\nerror=5\nerror=?\nheight=3\nwidth=4\n";
        type(scope + "wi\nfuture=7", scope.size() + 2);
        trigger();
        QTRY_VERIFY(picker->property("opened").toBool());
        QTRY_COMPARE(item("variableList")->property("count").toInt(), 2);
        QVERIFY(!item("variableSearch")->isVisible());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(editor->property("text").toString(), scope + "width\nfuture=7");
        QTRY_COMPARE(pad.detail()["value"].toString(), "4");
        QVERIFY(editor->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QTRY_COMPARE(editor->property("text").toString(), scope + "wi\nfuture=7");
        QTest::keyClick(window, Qt::Key_Left, Qt::ShiftModifier);
        QTest::keyClick(window, Qt::Key_Left, Qt::ShiftModifier);
        trigger();
        QTRY_VERIFY(picker->property("opened").toBool());
        // Undo recalculates asynchronously. The popup can open before its model is ready.
        auto list = item("variableList");
        QVERIFY(list);
        QTRY_COMPARE(list->property("count").toInt(), 2);
        QTRY_VERIFY(list->hasActiveFocus());
        QTRY_COMPARE(list->property("currentIndex").toInt(), 0);
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(list->property("currentIndex").toInt(), 1);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(editor->property("text").toString(), scope + "height\nfuture=7");
        QString more;
        for (int i = 0; i < 11; ++i)
            more += "part" + QString::number(i) + "=" + QString::number(i) + "\n";
        type(more);
        trigger();
        QTRY_VERIFY(picker->property("opened").toBool());
        QTRY_VERIFY(item("variableSearch")->hasActiveFocus());
        window->resize(800, 960);
        QTRY_VERIFY(!item("variableSearch")->isVisible());
        window->resize(800, 620);
        QTRY_VERIFY(item("variableSearch")->hasActiveFocus());
        if (visual::enabled()) {
            QTRY_COMPARE(list->property("count").toInt(), 11);
            visual::capture(window, pad, "variables");
        }
        if (qEnvironmentVariableIsSet("THICKMARKS_SHOT")) {
            QTest::qWait(100);
            QVERIFY(window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") +
                                              ".variables.png"));
        }
        QTest::keyClick(window, Qt::Key_7);
        QTRY_COMPARE(item("variableList")->property("count").toInt(), 1);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(editor->property("text").toString(), more + "part7");
        QVERIFY(QMetaObject::invokeMethod(panel, "open"));
        QTRY_VERIFY(panel->property("opened").toBool());
        if (visual::enabled()) {
            QTRY_COMPARE(pad.detail()["value"].toString(), "7");
            visual::capture(window, pad, "shortcuts");
        }
        if (qEnvironmentVariableIsSet("THICKMARKS_SHOT")) {
            QTest::qWait(100);
            QVERIFY(window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") +
                                              ".shortcuts.png"));
        }
        auto bind = item("shortcut_insert");
        QVERIFY(bind);
        QTest::mouseClick(window, Qt::LeftButton, {},
                          bind->mapToScene(bind->boundingRect().center()).toPoint());
        QTest::keyClick(window, Qt::Key_F6);
        QTRY_COMPARE(bind->property("text").toString(), "F6");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!panel->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_F6);
        QTRY_VERIFY(picker->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(editor->hasActiveFocus());
        QCOMPARE(editor->property("text").toString(), more + "part7");
    }
};
#ifdef THICKMARKS_SKETCH
int main(int argc, char** argv) {
    QtWebEngineQuick::initialize();
    QGuiApplication app(argc, argv);
    Ui test;
    return QTest::qExec(&test, argc, argv);
}
#else
QTEST_MAIN(Ui)
#endif
#include "ui.moc"
