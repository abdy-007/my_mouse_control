#pragma once

#include <QStringList>

// The command line, for scripts and keybindings; it needs no display.
namespace Cli {
// Whether these arguments (without the program's name) are a command rather
// than a request to open the window.
bool handles(const QStringList &arguments);
int run(const QStringList &arguments);
} // namespace Cli
