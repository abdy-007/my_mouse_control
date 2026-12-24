#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "actions.h"
#include "backend.h"
#include "keys.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class MyMouseControlTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    // --- The bytes ---

    void configReadsTheLayout() {
        // The start of the settings as a real mouse had them: the bytes, not
        // this program, say where things are.
        SimulatedMouse mouse;
        QByteArray image = mouse.eeprom;
        image.replace(0x0a4, 28, QByteArray::fromHex("008202").leftJustified(27, 0) + char(0xde));
        image.replace(0x0c0, 49, QByteArray::fromHex("01010000" "01080002" "0692003c" "01020000" "01100000" "09010000"
                                                      "01040000" "02000011" "09020000").leftJustified(48, 0) + char(0x78));
        image.replace(0x02b, 5, QByteArray::fromHex("056487ba00"));
        image[0xa3] = char(MouseConfig::checksum(image.left(0xa3)));
        image.replace(0x3f8, 8, QByteArray::fromHex("0604000000000050"));
        const MouseConfig config(image);
        QVERIFY(config.isValid());
        QCOMPARE(config.profile(), 0);
        QCOMPARE(config.lightMode(), 1);
        QCOMPARE(config.lightSpeed(), 1);
        QVERIFY(!config.fullBrightness());
        QCOMPARE(config.stage(), 2);
        QCOMPARE(config.stageCount(), 6);
        QCOMPARE(config.dpi(0), 1000);
        QCOMPARE(config.dpi(1), 1600);
        QCOMPARE(config.dpi(5), 6400);
        QCOMPARE(config.reportRate(), 1000);
        QCOMPARE(Actions::id(config.binding(0, 1)), QString("left"));
        QCOMPARE(Actions::id(config.binding(0, 2)), QString("right"));
        QCOMPARE(Actions::id(config.binding(0, 3)), QString("middle"));
        QCOMPARE(Actions::id(config.binding(0, 4)), QString("forward"));
        QCOMPARE(Actions::id(config.binding(0, 5)), QString("back"));
        QCOMPARE(Actions::id(config.binding(0, 6)), QString("dpi-up"));
        QCOMPARE(Actions::id(config.binding(0, 7)), QString("dpi-down"));
        QCOMPARE(Actions::id(config.binding(0, 8)), QString("fire"));
        QCOMPARE(Actions::id(config.binding(0, 9)), QString("key:n"));
    }

    void configSettingsRoundTrip() {
        SimulatedMouse mouse;
        MouseConfig config(mouse.eeprom);
        for (int mode = 0; mode < MouseConfig::LightModeCount; ++mode) {
            config.setLightMode(mode);
            QCOMPARE(config.lightMode(), mode);
        }
        for (int speed = 0; speed < MouseConfig::SpeedCount; ++speed) {
            config.setLightSpeed(speed);
            QCOMPARE(config.lightSpeed(), speed);
        }
        for (const int rate : MouseConfig::reportRates()) {
            config.setReportRate(rate);
            QCOMPARE(config.reportRate(), rate);
        }
        for (int stage = 0; stage < MouseConfig::StageCount; ++stage)
            config.setDpi(stage, MouseConfig::dpiSteps()[stage * 2]);
        for (int stage = 0; stage < MouseConfig::StageCount; ++stage)
            QCOMPARE(config.dpi(stage), MouseConfig::dpiSteps()[stage * 2]);
        config.setStage(5);
        config.setStageCount(3);
        QCOMPARE(config.stage(), 2);
        config.setProfile(1);
        QCOMPARE(config.profile(), 1);
        // Any other high half runs a recoil macro, which hung the real mouse.
        QCOMPARE(quint8(config.image()[0xa4]), quint8(0xf1));
        QCOMPARE(config.image().mid(0xa7, 4), QByteArray(4, 0));
        config.setBinding(1, 9, MouseConfig::keyBinding(MouseConfig::Super, 0x68));
        QCOMPARE(Actions::describe(config.binding(1, 9)), QString("Super + F13"));
        QCOMPARE(config.binding(0, 9), MouseConfig::defaultBinding(0, 9));
        QVERIFY(config.isValid());
    }

    void configRefusesOtherBytes() {
        SimulatedMouse mouse;
        QByteArray image = mouse.eeprom;
        QVERIFY(MouseConfig(image).isValid());
        image[0xc5] = 0x55;
        QVERIFY(!MouseConfig(image).isValid());
        QVERIFY(!MouseConfig(QByteArray(MouseConfig::Size, char(0xff))).isValid());
        QVERIFY(!MouseConfig(mouse.eeprom.left(100)).isValid());
        QVERIFY(!MouseConfig().isValid());
    }

    void everyActionHasItsOwnNameAndBytes() {
        QSet<QString> ids, labels;
        for (const auto &action : Actions::all()) {
            ids << action.id;
            labels << action.group + action.label;
            QCOMPARE(Actions::id(action.binding), action.id);
            QCOMPARE(Actions::describe(action.binding), action.label);
        }
        QCOMPARE(ids.size(), Actions::all().size());
        QCOMPARE(labels.size(), Actions::all().size());
    }

    void keysParse() {
        int modifiers = 0, usage = 0;
        QVERIFY(Keys::parse("ctrl+shift+t", &modifiers, &usage));
        QCOMPARE(modifiers, int(MouseConfig::Ctrl | MouseConfig::Shift));
        QCOMPARE(usage, 0x17);
        QVERIFY(Keys::parse("super", &modifiers, &usage));
        QCOMPARE(usage, 0);
        QVERIFY(!Keys::parse("ctrl+nonsense", &modifiers, &usage));
        QVERIFY(!Keys::parse("t+ctrl", &modifiers, &usage));
        QVERIFY(!Keys::parse("", &modifiers, &usage));
        // The position counts: this scan code is Z on a German keyboard.
        QCOMPARE(Keys::usageFromPress(Qt::Key_Z, 21 + 8), 0x1c);
        QCOMPARE(Keys::usageFromPress(Qt::Key_Z, 0), 0x1d);
        QCOMPARE(Keys::usageFromPress(Qt::Key_Shift, 42 + 8), 0);
    }

    // --- Writing ---

    void applyWritesOnlySettings() {
        SimulatedMouse mouse;
        // Something in every place this app has no business in.
        for (int address : {0x000, 0x1f0, 0x3f0, 0x3f7})
            QVERIFY(address < mouse.eeprom.size());
        mouse.eeprom.replace(0x3f0, 8, QByteArray::fromHex("04000310001a75f0"));
        mouse.eeprom.replace(0x1f0, 4, "abcd");
        MouseConfig before(mouse.eeprom), after = before;
        after.setProfile(1);
        after.setBinding(1, 4, MouseConfig::keyBinding(0, 0x04));
        after.setLightMode(6);
        after.setLightSpeed(0);
        after.setDpi(2, 400);
        after.setStageColor(3, QColor("#123456"));
        QVERIFY(mouse.sendConfig(before, after));
        // Not yet: the mouse takes a moment to store it.
        QVERIFY(!mouse.hasStored(after));
        QVERIFY(!mouse.hasStored(after));
        QVERIFY(mouse.hasStored(after));
        QCOMPARE(mouse.eeprom, after.image());
        QCOMPARE(mouse.eeprom.mid(0x3f0, 8), QByteArray::fromHex("04000310001a75f0"));
        QCOMPARE(mouse.eeprom.mid(0x1f0, 4), QByteArray("abcd"));

        const int writes = mouse.writes;
        QVERIFY(mouse.sendConfig(after, after));
        QCOMPARE(mouse.writes, writes);

        MouseConfig broken(QByteArray(MouseConfig::Size, 0));
        QVERIFY(!mouse.sendConfig(after, broken));
        QCOMPARE(mouse.writes, writes);
    }

    void backendChangesUndoesAndRedoes() {
        QTemporaryDir dir;
        auto *mouse = new SimulatedMouse;
        const QByteArray original = mouse->eeprom;
        Backend backend([&](HidrawMouse::Problem *) { return mouse; }, dir.path());
        QCOMPARE(backend.state(), QString("connected"));
        QCOMPARE(backend.buttons().size(), 9);

        backend.bindKey(9, 0, 0x68);
        QCOMPARE(backend.buttons()[8].toMap()["action"].toString(), QString("F13"));
        backend.setLightMode(4);
        backend.setProfile(1);
        QCOMPARE(backend.buttons()[8].toMap()["id"].toString(), QString("sniper"));
        backend.undo();
        backend.undo();
        backend.undo();
        QVERIFY(!backend.canUndo());
        QCOMPARE(mouse->eeprom, original);
        backend.redo();
        QCOMPARE(backend.buttons()[8].toMap()["action"].toString(), QString("F13"));

        // The first settings ever seen are kept, whatever happens after.
        QFile backup(dir.filePath("original.bin"));
        QVERIFY(backup.open(QIODevice::ReadOnly));
        QCOMPARE(backup.readAll(), original);
    }

    void backendKeepsALeftClick() {
        QTemporaryDir dir;
        auto *mouse = new SimulatedMouse;
        Backend backend([&](HidrawMouse::Problem *) { return mouse; }, dir.path());
        backend.bindAction(1, "disabled");
        QCOMPARE(backend.buttons()[0].toMap()["id"].toString(), QString("left"));
        QVERIFY(!backend.error().isEmpty());
        QCOMPARE(mouse->writes, 0);
        // With another button for it, the first is free.
        backend.bindAction(9, "left");
        QVERIFY(backend.error().isEmpty());
        backend.bindAction(1, "disabled");
        QCOMPARE(backend.buttons()[0].toMap()["id"].toString(), QString("disabled"));
    }

    void backendSaysWhenAChangeDidntStick() {
        QTemporaryDir dir;
        auto *mouse = new SimulatedMouse;
        Backend backend([&](HidrawMouse::Problem *) { return mouse; }, dir.path());
        mouse->forgetful = true;
        backend.setLightMode(3);
        QTRY_COMPARE(backend.lightMode(), 1);
        QVERIFY(!backend.error().isEmpty());
        QVERIFY(!backend.canUndo());
        mouse->unplugged = true;
        backend.setLightMode(3);
        QCOMPARE(backend.state(), QString("missing"));
    }

    void backendRestartsForANewRate() {
        QTemporaryDir dir;
        auto *mouse = new SimulatedMouse;
        bool gone = false;
        const auto open = [&](HidrawMouse::Problem *problem) -> Mouse * {
            *problem = HidrawMouse::Problem::Missing;
            return gone ? nullptr : mouse;
        };
        Backend backend(open, dir.path());
        backend.setLightMode(2);
        backend.setReportRate(500);
        QCOMPARE(backend.reportRate(), 500);
        QCOMPARE(mouse->restarts, 0);
        // The slow store must not flash the old settings into the window.
        QTest::qWait(300);
        backend.refresh();
        QCOMPARE(backend.lightMode(), 2);
        QTRY_COMPARE(mouse->restarts, 1);
        // Off the bus for a moment, which is no reason to ask for a mouse.
        gone = mouse->unplugged = true;
        QTRY_COMPARE(backend.state(), QString("restarting"));
    }

    void backendSaysWhyThereIsNoMouse() {
        QTemporaryDir dir;
        auto answer = HidrawMouse::Problem::NoAccess;
        const auto opener = [&](HidrawMouse::Problem *problem) -> Mouse * { *problem = answer; return nullptr; };
        QCOMPARE(Backend(opener, dir.path()).state(), QString("noAccess"));
        answer = HidrawMouse::Problem::Missing;
        QCOMPARE(Backend(opener, dir.path()).state(), QString("missing"));
        // The right id with other bytes inside is left alone.
        Backend strange([](HidrawMouse::Problem *) { auto *mouse = new SimulatedMouse; mouse->eeprom[0xc1] = 0x33; return mouse; }, dir.path());
        QCOMPARE(strange.state(), QString("unsupported"));
        QVERIFY(!QFile::exists(dir.filePath("original.bin")));
    }

    void theRightInterfaceIsFound() {
        QTemporaryDir dir;
        const auto add = [&](const QString &name, const QByteArray &id, const QByteArray &descriptor) {
            const QString device = dir.filePath(name + "/device");
            return QDir().mkpath(device) && write(device + "/uevent", "HID_ID=" + id + "\nHID_NAME=x\n")
                && write(device + "/report_descriptor", descriptor);
        };
        QVERIFY(add("hidraw0", "0018:000006CB:0000CE2D", "\x85\x40\x85\x41"));
        QVERIFY(add("hidraw1", "0003:00001BCF:000008B8", "\x05\x01\x09\x02"));
        QVERIFY(HidrawMouse::find(dir.path()).isEmpty());
        QVERIFY(add("hidraw2", "0003:00001BCF:000008B8", "\x05\x01\x85\x40\x85\x41"));
        QCOMPARE(HidrawMouse::find(dir.path()), QString("/dev/hidraw2"));
    }

    // --- The desktop ---

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *mouse = new SimulatedMouse;
        Backend backend([&](HidrawMouse::Problem *) { return mouse; }, dir.path());

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        const auto click = [&](const QString &name, QQuickItem *from = nullptr) {
            auto *target = item(from ? from : window->contentItem(), name);
            if (!target)
                return false;
            // Layouts settle when a frame is drawn, which is what a person sees
            // before clicking.
            QSignalSpy drawn(window, &QQuickWindow::frameSwapped);
            window->update();
            if (!drawn.wait())
                return false;
            QTest::mouseClick(window, Qt::LeftButton, {}, target->mapToScene({target->width() / 2, target->height() / 2}).toPoint());
            return true;
        };
        const auto buttonId = [&](int button) { return backend.buttons()[button - 1].toMap()["id"].toString(); };

        // Bind the thumb button to a key typed into the dialog.
        auto *dialog = window->findChild<QObject *>("bindDialog");
        auto *overlay = dialog->property("contentItem").value<QQuickItem *>();
        QVERIFY(click("button9"));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(click("group0", overlay));
        QVERIFY(click("capture", overlay));
        // Q would quit, and Escape would close the dialog, anywhere else.
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(item(overlay, "captured")->property("text").toString(), QString("Esc"));
        QTest::keyClick(window, Qt::Key_Q, Qt::ControlModifier);
        QCOMPARE(item(overlay, "captured")->property("text").toString(), QString("Ctrl + Q"));
        QVERIFY(click("modifier8", overlay));
        QCOMPARE(dialog->property("modifiers").toInt(), 9);
        QVERIFY(click("bindKey", overlay));
        QCOMPARE(buttonId(9), QString("key:super+ctrl+q"));
        QTRY_VERIFY(!dialog->property("visible").toBool());

        // And to an action, from the keyboard this time.
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Up);
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(click("marker8"));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(click("group3", overlay));
        QVERIFY(click("do-play", overlay));
        QCOMPARE(buttonId(8), QString("play"));
        QTRY_VERIFY(!dialog->property("visible").toBool());

        QVERIFY(click("profile1"));
        QCOMPARE(backend.profile(), 1);
        QCOMPARE(buttonId(8), QString("fire"));
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(backend.profile(), 0);

        QTest::keyClick(window, Qt::Key_2);
        QVERIFY(click("light2"));
        QCOMPARE(backend.lightMode(), 2);
        QVERIFY(click("half"));
        QVERIFY(!backend.fullBrightness());
        auto *speed = item(window->contentItem(), "speed");
        QCOMPARE(speed->property("value").toInt(), backend.lightSpeed());
        const auto on = [&](qreal part) { return speed->mapToScene({speed->width() * part, speed->height() / 2}).toPoint(); };
        const int writes = mouse->writes;
        QTest::mousePress(window, Qt::LeftButton, {}, on(0.7));
        QTest::mouseMove(window, on(0.4));
        QTest::mouseMove(window, on(0.02));
        QCOMPARE(mouse->writes, writes);
        QTest::mouseRelease(window, Qt::LeftButton, {}, on(0.02));
        QCOMPARE(backend.lightSpeed(), 0);

        QTest::keyClick(window, Qt::Key_3);
        QVERIFY(click("stage3"));
        QCOMPARE(backend.stage(), 3);
        auto *colors = window->findChild<QObject *>("colorDialog");
        QVERIFY(click("color0"));
        QTRY_VERIFY(colors->property("opened").toBool());
        QVERIFY(click("swatch#00ffff", colors->property("contentItem").value<QQuickItem *>()));
        QVERIFY(click("useColor", colors->property("contentItem").value<QQuickItem *>()));
        QCOMPARE(backend.stages()[0].toMap()["color"].value<QColor>(), QColor("#00ffff"));
        QTRY_VERIFY(!colors->property("visible").toBool());

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(MyMouseControlTests)
#include "my-mouse-control_tests.moc"
