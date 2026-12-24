#include "actions.h"

#include "keys.h"

namespace {

// Whether two bindings do the same thing. A mouse button's last byte pairs it
// with a second one, and the low DPI button's second is a setting of its own.
bool same(const MouseConfig::Binding &a, const MouseConfig::Binding &b) {
    if (a[0] == 0x01 && b[0] == 0x01)
        return a[1] == b[1];
    return (a[0] == 0x05 && b[0] == 0x05) || a == b;
}

} // namespace

QList<Actions::Action> Actions::all() {
    const QString mouse = tr("Mouse"), dpi = tr("DPI and light"), media = tr("Media"), system = tr("System");
    return {
        {"left", mouse, tr("Left click"), {0x01, 0x01, 0, 0}},
        {"right", mouse, tr("Right click"), {0x01, 0x02, 0, 0}},
        {"middle", mouse, tr("Middle click"), {0x01, 0x04, 0, 0}},
        {"forward", mouse, tr("Forward"), {0x01, 0x10, 0, 0}},
        {"back", mouse, tr("Back"), {0x01, 0x08, 0, 0}},
        {"fire", mouse, tr("Rapid click while held"), {0x06, 0x92, 0, 0x3c}},
        {"fire3", mouse, tr("Triple click"), {0x06, 0x12, 0, 0x3c}},
        {"disabled", mouse, tr("Nothing"), {0, 0, 0, 0}},

        {"dpi-up", dpi, tr("DPI up"), {0x09, 0x01, 0, 0}},
        {"dpi-down", dpi, tr("DPI down"), {0x09, 0x02, 0, 0}},
        {"dpi-loop", dpi, tr("Next DPI, in a loop"), {0x09, 0x00, 0, 0}},
        {"sniper", dpi, tr("Low DPI while held"), {0x05, 0x01, 0, 0}},
        {"light-mode", dpi, tr("Next light mode"), {0x0e, 0x00, 0, 0}},
        {"light-toggle", dpi, tr("Light on or off"), {0x08, 0x00, 0, 0}},
        {"rate", dpi, tr("Next report rate"), {0x0c, 0x00, 0, 0}},
        {"profile-office", dpi, tr("Office profile"), {0x07, 0x80, 0xf0, 0}},
        {"profile-game", dpi, tr("Game profile"), {0x07, 0x81, 0xf0, 0}},

        {"play", media, tr("Play or pause"), {0x03, 0x00, 0xcd, 0}},
        {"stop", media, tr("Stop"), {0x03, 0x00, 0xb7, 0}},
        {"next", media, tr("Next track"), {0x03, 0x00, 0xb5, 0}},
        {"previous", media, tr("Previous track"), {0x03, 0x00, 0xb6, 0}},
        {"volume-up", media, tr("Volume up"), {0x03, 0x00, 0xe9, 0}},
        {"volume-down", media, tr("Volume down"), {0x03, 0x00, 0xea, 0}},
        {"mute", media, tr("Mute"), {0x03, 0x00, 0xe2, 0}},

        {"browser-home", system, tr("Browser home"), {0x03, 0x02, 0x23, 0}},
        {"browser-search", system, tr("Browser search"), {0x03, 0x02, 0x21, 0}},
        {"browser-refresh", system, tr("Browser refresh"), {0x03, 0x02, 0x27, 0}},
        {"files", system, tr("File manager"), {0x03, 0x01, 0x94, 0}},
        {"calculator", system, tr("Calculator"), {0x03, 0x01, 0x92, 0}},
        {"sleep", system, tr("Sleep"), {0x04, 0x02, 0, 0}},
        {"power", system, tr("Power off"), {0x04, 0x01, 0, 0}},
    };
}

QString Actions::describe(const MouseConfig::Binding &binding) {
    if (isKey(binding)) {
        const QString keys = Keys::describe(binding[1], binding[2], binding[3]);
        return keys.isEmpty() ? tr("Nothing") : keys;
    }
    for (const Action &action : all())
        if (same(action.binding, binding))
            return action.label;
    switch (binding[0]) {
    case 0x06:
        return tr("Rapid click");
    case 0x10:
        return tr("Macro stored in the mouse");
    default:
        return tr("Unknown (%1)").arg(QString::fromLatin1(
            QByteArray(reinterpret_cast<const char *>(binding.data()), qsizetype(binding.size())).toHex(' ')));
    }
}

QString Actions::id(const MouseConfig::Binding &binding) {
    if (isKey(binding))
        return "key:" + Keys::describe(binding[1], binding[2], binding[3]).remove(' ').toLower();
    for (const Action &action : all())
        if (same(action.binding, binding))
            return action.id;
    return "raw:" + QString::fromLatin1(
               QByteArray(reinterpret_cast<const char *>(binding.data()), qsizetype(binding.size())).toHex());
}

QString Actions::buttonName(int button) {
    switch (button) {
    case 1: return tr("Left button");
    case 2: return tr("Right button");
    case 3: return tr("Wheel");
    case 4: return tr("Front side button");
    case 5: return tr("Rear side button");
    case 6: return tr("Upper top button");
    case 7: return tr("Lower top button");
    case 8: return tr("Edge button");
    case 9: return tr("Thumb button");
    default: return {};
    }
}

QString Actions::lightModeName(int mode) {
    switch (mode) {
    case 0: return tr("DPI color breathing");
    case 1: return tr("Streaming");
    case 2: return tr("Neon");
    case 3: return tr("Flowing");
    case 4: return tr("Waltz");
    case 5: return tr("Four seasons");
    case 6: return tr("Off");
    default: return {};
    }
}

QStringList Actions::lightModeIds() {
    return {"dpi", "streaming", "neon", "flowing", "waltz", "seasons", "off"};
}
