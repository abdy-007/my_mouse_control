#include "cli.h"

#include "actions.h"
#include "keys.h"
#include "mouse.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTextStream>
#include <QThread>

#include <memory>

namespace {

// The command line speaks English, as commands do, and stays out of the catalogs.
constexpr auto usage = R"(Usage: my-mouse-control [command]

Without a command, opens the window.

  status [--json]                 Show every setting
  profile office|game             Switch the profile
  bind BUTTON ACTION              Bind button 1-9 in the active profile
  actions                         List what a button can do
  light MODE                      dpi, streaming, neon, flowing, waltz, seasons, off
  speed 1-8                       Speed of the light
  brightness full|half
  dpi STAGE [VALUE]               Go to stage 1-6, or set its DPI
  stages 1-6                      How many DPI stages are in use
  color STAGE #RRGGBB             Color of a stage, for the "dpi" light
  rate 125|250|500|1000           Report rate in Hz
  backup FILE | restore FILE      Save the settings, or put them back

A key is bound as key:NAME, with modifiers: key:f13, key:ctrl+shift+t, key:super+1.
)";

int fail(const QString &message) {
    QTextStream(stderr) << "my-mouse-control: " << message << '\n';
    return 1;
}

const QStringList profileIds{"office", "game"};

QJsonObject describe(const MouseConfig &config) {
    QJsonObject bindings;
    for (int profile = 0; profile < MouseConfig::ProfileCount; ++profile) {
        QJsonObject buttons;
        for (int button = 1; button <= MouseConfig::ButtonCount; ++button)
            buttons[QString::number(button)] = Actions::id(config.binding(profile, button));
        bindings[profileIds[profile]] = buttons;
    }
    QJsonArray stages;
    for (int stage = 0; stage < config.stageCount(); ++stage)
        stages << QJsonObject{{"dpi", config.dpi(stage)}, {"color", config.stageColor(stage).name()}};
    return {{"profile", profileIds[config.profile()]},
            {"buttons", bindings},
            {"light", QJsonObject{{"mode", Actions::lightModeIds()[config.lightMode()]},
                                  {"speed", config.lightSpeed() + 1},
                                  {"brightness", config.fullBrightness() ? "full" : "half"}}},
            {"dpi", QJsonObject{{"stage", config.stage() + 1}, {"stages", stages}}},
            {"rate", config.reportRate()}};
}

void print(const MouseConfig &config) {
    QTextStream out(stdout);
    out << "Profile     " << profileIds[config.profile()] << '\n';
    for (int button = 1; button <= MouseConfig::ButtonCount; ++button)
        out << "  " << button << "  " << Actions::buttonName(button).leftJustified(20)
            << Actions::id(config.binding(config.profile(), button)) << '\n';
    out << "Light       " << Actions::lightModeIds()[config.lightMode()] << ", speed " << config.lightSpeed() + 1 << ", "
        << (config.fullBrightness() ? "full" : "half") << " brightness\n";
    for (int stage = 0; stage < config.stageCount(); ++stage)
        out << (stage == config.stage() ? "DPI stage * " : "DPI stage   ") << stage + 1 << "  "
            << QString::number(config.dpi(stage)).leftJustified(6) << config.stageColor(stage).name() << '\n';
    out << "Report rate " << config.reportRate() << " Hz\n";
}

bool parseBinding(const QString &text, MouseConfig::Binding *binding) {
    if (text.startsWith("key:")) {
        int modifiers = 0, key = 0;
        if (!Keys::parse(text.mid(4), &modifiers, &key))
            return false;
        *binding = MouseConfig::keyBinding(modifiers, key);
        return true;
    }
    for (const auto &action : Actions::all())
        if (action.id == text) {
            *binding = action.binding;
            return true;
        }
    return false;
}

} // namespace

bool Cli::handles(const QStringList &arguments) {
    return !arguments.isEmpty();
}

int Cli::run(const QStringList &arguments) {
    QTextStream out(stdout);
    const QString command = arguments.value(0);
    const QString first = arguments.value(1), second = arguments.value(2);
    if (command == "--help" || command == "-h" || command == "help") {
        out << usage;
        return 0;
    }
    if (command == "--version") {
        out << "my-mouse-control " << QCoreApplication::applicationVersion() << '\n';
        return 0;
    }
    if (command == "actions") {
        for (const auto &action : Actions::all())
            out << action.id.leftJustified(18) << action.label << '\n';
        out << QString("key:NAME").leftJustified(18) << "A key, such as key:f13 or key:ctrl+shift+t\n";
        return 0;
    }

    // Everything that can be wrong with the request is found before the mouse
    // is touched.
    std::function<void(MouseConfig &)> edit;
    MouseConfig restored;
    bool number = false;
    const int value = first.toInt(&number);
    const auto within = [&](int low, int high) { return number && value >= low && value <= high; };
    const qsizetype expected = command == "status"  ? (first == "--json" ? 2 : 1)
                               : command == "dpi"   ? (second.isEmpty() ? 2 : 3)
                               : command == "bind" || command == "color" ? 3
                                                                         : 2;
    static const QStringList commands{"status", "profile", "bind", "light", "speed", "brightness", "dpi",
                                      "stages", "color", "rate", "backup", "restore"};
    if (!commands.contains(command))
        return fail("no such command: " + command + "; see --help");
    if (arguments.size() != expected)
        return fail("wrong number of arguments; see --help");

    if (command == "status" || command == "backup") {
    } else if (command == "profile" && profileIds.contains(first)) {
        edit = [&](MouseConfig &config) {
            if (config.profile() != profileIds.indexOf(first))
                config.setProfile(int(profileIds.indexOf(first)));
        };
    } else if (command == "bind" && within(1, MouseConfig::ButtonCount)) {
        MouseConfig::Binding binding{};
        if (!parseBinding(second, &binding))
            return fail("no such action: " + second + "; see `my-mouse-control actions`");
        edit = [=](MouseConfig &config) { config.setBinding(config.profile(), value, binding); };
    } else if (command == "light" && Actions::lightModeIds().contains(first)) {
        edit = [&](MouseConfig &config) { config.setLightMode(int(Actions::lightModeIds().indexOf(first))); };
    } else if (command == "speed" && within(1, MouseConfig::SpeedCount)) {
        edit = [=](MouseConfig &config) { config.setLightSpeed(value - 1); };
    } else if (command == "brightness" && (first == "full" || first == "half")) {
        edit = [&](MouseConfig &config) { config.setFullBrightness(first == "full"); };
    } else if (command == "dpi" && within(1, MouseConfig::StageCount)) {
        if (second.isEmpty()) {
            edit = [=](MouseConfig &config) { config.setStage(value - 1); };
        } else {
            const int dpi = second.toInt();
            if (!MouseConfig::dpiSteps().contains(dpi)) {
                QStringList steps;
                for (const int step : MouseConfig::dpiSteps())
                    steps << QString::number(step);
                return fail("the sensor has these DPI values: " + steps.join(", "));
            }
            edit = [=](MouseConfig &config) { config.setDpi(value - 1, dpi); };
        }
    } else if (command == "stages" && within(1, MouseConfig::StageCount)) {
        edit = [=](MouseConfig &config) { config.setStageCount(value); };
    } else if (command == "color" && within(1, MouseConfig::StageCount) && QColor::isValidColorName(second)) {
        edit = [=](MouseConfig &config) { config.setStageColor(value - 1, QColor(second)); };
    } else if (command == "rate" && MouseConfig::reportRates().contains(value)) {
        edit = [=](MouseConfig &config) { config.setReportRate(value); };
    } else if (command == "restore") {
        QFile file(first);
        if (!file.open(QIODevice::ReadOnly))
            return fail(first + ": " + file.errorString());
        restored = MouseConfig(file.read(MouseConfig::Size));
        if (!restored.isValid())
            return fail(first + " isn't a backup of this mouse");
        edit = [&](MouseConfig &config) { config.takeSettingsFrom(restored); };
    } else {
        return fail("don't understand: " + arguments.join(' ') + "; see --help");
    }

    HidrawMouse::Problem problem = HidrawMouse::Problem::None;
    std::unique_ptr<Mouse> mouse(HidrawMouse::open(&problem));
    if (problem == HidrawMouse::Problem::NoAccess)
        return fail("no access to the mouse; open the window once and choose Allow access");
    if (problem == HidrawMouse::Problem::Unsupported)
        return fail("this mouse has a chip I don't know");
    if (!mouse)
        return fail("no MG330 is plugged in");
    MouseConfig before;
    if (!mouse->readConfig(&before) || !before.isValid())
        return fail("couldn't read the mouse's settings");

    if (command == "status") {
        if (first == "--json")
            out << QJsonDocument(describe(before)).toJson();
        else
            print(before);
        return 0;
    }
    if (command == "backup") {
        QSaveFile file(first);
        file.setDirectWriteFallback(false);
        if (!file.open(QIODevice::WriteOnly) || file.write(before.image()) != MouseConfig::Size || !file.commit())
            return fail(first + ": " + file.errorString());
        return 0;
    }

    MouseConfig after = before;
    edit(after);
    if (after == before)
        return 0;
    if (!after.hasLeftClick(after.profile()))
        return fail("one button has to stay a left click");
    if (!mouse->sendConfig(before, after))
        return fail("the mouse stopped answering");
    // Leaving earlier would let the next command read the old settings, and
    // write some of them back.
    int attempts = Mouse::StoreAttempts;
    do {
        if (attempts-- == 0)
            return fail("the mouse didn't keep the change");
        QThread::msleep(Mouse::StoreInterval);
    } while (!mouse->hasStored(after));
    if (after.reportRate() != before.reportRate())
        mouse->restart();
    return 0;
}
