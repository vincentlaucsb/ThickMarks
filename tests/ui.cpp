#include "pad.hpp"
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
        if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
            QVERIFY(window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT")));
        window->setProperty("theme", 2);
        window->resize(510, 720);
        QTest::qWait(100);
        verifyRuler();
        if (qEnvironmentVariableIsSet("THICKMARKS_SHOT"))
            QVERIFY(
                window->grabWindow().save(qEnvironmentVariable("THICKMARKS_SHOT") + ".narrow.png"));
        window->resize(1180, 780);
        QTest::qWait(120);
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
QTEST_MAIN(Ui)
#include "ui.moc"
