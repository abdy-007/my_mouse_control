#include "keys.h"

#include "mouseconfig.h"

#include <QStringList>

#include <linux/input-event-codes.h>

namespace {

constexpr Keys::Key keys[] = {
    {0x04, "A", KEY_A, Qt::Key_A}, {0x05, "B", KEY_B, Qt::Key_B}, {0x06, "C", KEY_C, Qt::Key_C},
    {0x07, "D", KEY_D, Qt::Key_D}, {0x08, "E", KEY_E, Qt::Key_E}, {0x09, "F", KEY_F, Qt::Key_F},
    {0x0a, "G", KEY_G, Qt::Key_G}, {0x0b, "H", KEY_H, Qt::Key_H}, {0x0c, "I", KEY_I, Qt::Key_I},
    {0x0d, "J", KEY_J, Qt::Key_J}, {0x0e, "K", KEY_K, Qt::Key_K}, {0x0f, "L", KEY_L, Qt::Key_L},
    {0x10, "M", KEY_M, Qt::Key_M}, {0x11, "N", KEY_N, Qt::Key_N}, {0x12, "O", KEY_O, Qt::Key_O},
    {0x13, "P", KEY_P, Qt::Key_P}, {0x14, "Q", KEY_Q, Qt::Key_Q}, {0x15, "R", KEY_R, Qt::Key_R},
    {0x16, "S", KEY_S, Qt::Key_S}, {0x17, "T", KEY_T, Qt::Key_T}, {0x18, "U", KEY_U, Qt::Key_U},
    {0x19, "V", KEY_V, Qt::Key_V}, {0x1a, "W", KEY_W, Qt::Key_W}, {0x1b, "X", KEY_X, Qt::Key_X},
    {0x1c, "Y", KEY_Y, Qt::Key_Y}, {0x1d, "Z", KEY_Z, Qt::Key_Z},
    {0x1e, "1", KEY_1, Qt::Key_1}, {0x1f, "2", KEY_2, Qt::Key_2}, {0x20, "3", KEY_3, Qt::Key_3},
    {0x21, "4", KEY_4, Qt::Key_4}, {0x22, "5", KEY_5, Qt::Key_5}, {0x23, "6", KEY_6, Qt::Key_6},
    {0x24, "7", KEY_7, Qt::Key_7}, {0x25, "8", KEY_8, Qt::Key_8}, {0x26, "9", KEY_9, Qt::Key_9},
    {0x27, "0", KEY_0, Qt::Key_0},
    {0x28, "Enter", KEY_ENTER, Qt::Key_Return}, {0x29, "Esc", KEY_ESC, Qt::Key_Escape},
    {0x2a, "Backspace", KEY_BACKSPACE, Qt::Key_Backspace}, {0x2b, "Tab", KEY_TAB, Qt::Key_Tab},
    {0x2c, "Space", KEY_SPACE, Qt::Key_Space},
    {0x2d, "-", KEY_MINUS, Qt::Key_Minus}, {0x2e, "=", KEY_EQUAL, Qt::Key_Equal},
    {0x2f, "[", KEY_LEFTBRACE, Qt::Key_BracketLeft}, {0x30, "]", KEY_RIGHTBRACE, Qt::Key_BracketRight},
    {0x31, "\\", KEY_BACKSLASH, Qt::Key_Backslash}, {0x33, ";", KEY_SEMICOLON, Qt::Key_Semicolon},
    {0x34, "'", KEY_APOSTROPHE, Qt::Key_Apostrophe}, {0x35, "`", KEY_GRAVE, Qt::Key_QuoteLeft},
    {0x36, ",", KEY_COMMA, Qt::Key_Comma}, {0x37, ".", KEY_DOT, Qt::Key_Period},
    {0x38, "/", KEY_SLASH, Qt::Key_Slash}, {0x39, "CapsLock", KEY_CAPSLOCK, Qt::Key_CapsLock},
    {0x3a, "F1", KEY_F1, Qt::Key_F1}, {0x3b, "F2", KEY_F2, Qt::Key_F2}, {0x3c, "F3", KEY_F3, Qt::Key_F3},
    {0x3d, "F4", KEY_F4, Qt::Key_F4}, {0x3e, "F5", KEY_F5, Qt::Key_F5}, {0x3f, "F6", KEY_F6, Qt::Key_F6},
    {0x40, "F7", KEY_F7, Qt::Key_F7}, {0x41, "F8", KEY_F8, Qt::Key_F8}, {0x42, "F9", KEY_F9, Qt::Key_F9},
    {0x43, "F10", KEY_F10, Qt::Key_F10}, {0x44, "F11", KEY_F11, Qt::Key_F11}, {0x45, "F12", KEY_F12, Qt::Key_F12},
    {0x46, "PrintScreen", KEY_SYSRQ, Qt::Key_Print}, {0x47, "ScrollLock", KEY_SCROLLLOCK, Qt::Key_ScrollLock},
    {0x48, "Pause", KEY_PAUSE, Qt::Key_Pause}, {0x49, "Insert", KEY_INSERT, Qt::Key_Insert},
    {0x4a, "Home", KEY_HOME, Qt::Key_Home}, {0x4b, "PageUp", KEY_PAGEUP, Qt::Key_PageUp},
    {0x4c, "Delete", KEY_DELETE, Qt::Key_Delete}, {0x4d, "End", KEY_END, Qt::Key_End},
    {0x4e, "PageDown", KEY_PAGEDOWN, Qt::Key_PageDown}, {0x4f, "Right", KEY_RIGHT, Qt::Key_Right},
    {0x50, "Left", KEY_LEFT, Qt::Key_Left}, {0x51, "Down", KEY_DOWN, Qt::Key_Down}, {0x52, "Up", KEY_UP, Qt::Key_Up},
    {0x53, "NumLock", KEY_NUMLOCK, Qt::Key_NumLock}, {0x54, "Num/", KEY_KPSLASH, 0},
    {0x55, "Num*", KEY_KPASTERISK, 0}, {0x56, "Num-", KEY_KPMINUS, 0}, {0x57, "NumPlus", KEY_KPPLUS, 0},
    {0x58, "NumEnter", KEY_KPENTER, Qt::Key_Enter}, {0x59, "Num1", KEY_KP1, 0}, {0x5a, "Num2", KEY_KP2, 0},
    {0x5b, "Num3", KEY_KP3, 0}, {0x5c, "Num4", KEY_KP4, 0}, {0x5d, "Num5", KEY_KP5, 0}, {0x5e, "Num6", KEY_KP6, 0},
    {0x5f, "Num7", KEY_KP7, 0}, {0x60, "Num8", KEY_KP8, 0}, {0x61, "Num9", KEY_KP9, 0}, {0x62, "Num0", KEY_KP0, 0},
    {0x63, "Num.", KEY_KPDOT, 0}, {0x64, "<", KEY_102ND, Qt::Key_Less}, {0x65, "Menu", KEY_COMPOSE, Qt::Key_Menu},
    {0x68, "F13", KEY_F13, Qt::Key_F13}, {0x69, "F14", KEY_F14, Qt::Key_F14}, {0x6a, "F15", KEY_F15, Qt::Key_F15},
    {0x6b, "F16", KEY_F16, Qt::Key_F16}, {0x6c, "F17", KEY_F17, Qt::Key_F17}, {0x6d, "F18", KEY_F18, Qt::Key_F18},
    {0x6e, "F19", KEY_F19, Qt::Key_F19}, {0x6f, "F20", KEY_F20, Qt::Key_F20}, {0x70, "F21", KEY_F21, Qt::Key_F21},
    {0x71, "F22", KEY_F22, Qt::Key_F22}, {0x72, "F23", KEY_F23, Qt::Key_F23}, {0x73, "F24", KEY_F24, Qt::Key_F24},
};

} // namespace

QString Keys::name(int usage) {
    for (const Key &key : keys)
        if (key.usage == usage)
            return QString::fromLatin1(key.name);
    return QStringLiteral("0x%1").arg(usage, 2, 16, QChar('0'));
}

int Keys::usageFromName(const QString &name) {
    for (const Key &key : keys)
        if (name.compare(QLatin1String(key.name), Qt::CaseInsensitive) == 0)
            return key.usage;
    return 0;
}

int Keys::usageFromPress(int qtKey, quint32 nativeScanCode) {
    // The scan code comes first: the mouse sends a position on the keyboard,
    // so on a German layout the key that types Z has to be stored as Y.
    if (nativeScanCode > 8)
        for (const Key &key : keys)
            if (key.scanCode == int(nativeScanCode - 8))
                return key.usage;
    for (const Key &key : keys)
        if (key.qtKey && key.qtKey == qtKey)
            return key.usage;
    return 0;
}

bool Keys::parse(const QString &combination, int *modifiers, int *usage) {
    *modifiers = 0;
    *usage = 0;
    const QStringList parts = combination.split('+', Qt::SkipEmptyParts);
    for (qsizetype i = 0; i < parts.size(); ++i) {
        const QString part = parts[i].trimmed().toLower();
        if (part == "ctrl")
            *modifiers |= MouseConfig::Ctrl;
        else if (part == "shift")
            *modifiers |= MouseConfig::Shift;
        else if (part == "alt")
            *modifiers |= MouseConfig::Alt;
        else if (part == "super")
            *modifiers |= MouseConfig::Super;
        else if (i == parts.size() - 1)
            *usage = usageFromName(part);
        else
            return false;
        if (i == parts.size() - 1 && !*usage && !*modifiers)
            return false;
    }
    // A name that means nothing is a mistake, even after a good modifier.
    const QString last = parts.isEmpty() ? QString() : parts.last().trimmed().toLower();
    return !last.isEmpty() && (*usage || QStringList{"ctrl", "shift", "alt", "super"}.contains(last));
}

QString Keys::describe(int modifiers, int usage, int secondUsage) {
    QStringList parts;
    if (modifiers & MouseConfig::Super)
        parts << "Super";
    if (modifiers & MouseConfig::Ctrl)
        parts << "Ctrl";
    if (modifiers & MouseConfig::Alt)
        parts << "Alt";
    if (modifiers & MouseConfig::Shift)
        parts << "Shift";
    for (const int key : {usage, secondUsage})
        if (key)
            parts << name(key);
    return parts.join(" + ");
}
