#pragma once

#include <QCoreApplication>
#include <QList>
#include <QString>

#include "mouseconfig.h"

// What a mouse button can do besides sending a key.
class Actions {
    Q_DECLARE_TR_FUNCTIONS(Actions)

public:
    struct Action {
        QString id; // for the command line
        QString group;
        QString label;
        MouseConfig::Binding binding;
    };

    // Built on each call, so the labels are in the language of the moment.
    static QList<Action> all();
    static QString describe(const MouseConfig::Binding &binding);
    static QString id(const MouseConfig::Binding &binding);
    static bool isKey(const MouseConfig::Binding &binding) { return binding[0] == 0x02; }
    static QString buttonName(int button);
    static QString lightModeName(int mode);
    static QStringList lightModeIds();
};
