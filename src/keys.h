#pragma once

#include <QString>

// Keyboard keys as the mouse sends them: USB HID usages.
namespace Keys {

struct Key {
    int usage;
    const char *name;  // as shown, and as typed on the command line
    int scanCode;      // evdev, which is what a key press on Wayland carries plus 8
    int qtKey;         // for when there is no scan code
};

QString name(int usage);
int usageFromName(const QString &name);
// 0 for a key the mouse can't send, modifiers included.
int usageFromPress(int qtKey, quint32 nativeScanCode);
// "ctrl+shift+a" to modifiers and a usage.
bool parse(const QString &combination, int *modifiers, int *usage);
QString describe(int modifiers, int usage, int secondUsage = 0);

} // namespace Keys
