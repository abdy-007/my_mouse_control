#include "backend.h"

#include "actions.h"
#include "keys.h"

#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

// Reads the rule from standard input, so nothing here is pasted into a shell.
constexpr auto installRule = "umask 022 && cat > /etc/udev/rules.d/70-my-mouse-control.rules"
                             " && udevadm control --reload"
                             " && udevadm trigger --action=add --subsystem-match=hidraw --settle";

} // namespace

Backend::Backend(Opener opener, const QString &dataDirectory, QObject *parent)
    : QObject(parent), m_open(std::move(opener)), m_dataDirectory(dataDirectory) {
    if (m_dataDirectory.isEmpty())
        m_dataDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    // Plugging in, unplugging, and udev granting access all touch /dev, in a
    // burst; one look once it has settled is enough.
    m_rescan.setSingleShot(true);
    m_rescan.setInterval(250);
    connect(&m_rescan, &QTimer::timeout, this, &Backend::connectMouse);
    m_devices.addPath("/dev");
    connect(&m_devices, &QFileSystemWatcher::directoryChanged, &m_rescan, qOverload<>(&QTimer::start));

    // The mouse reports a press of its DPI button before it has stored it.
    m_reread.setSingleShot(true);
    m_reread.setInterval(200);
    connect(&m_reread, &QTimer::timeout, this, &Backend::refresh);

    m_confirm.setSingleShot(true);
    m_confirm.setInterval(Mouse::StoreInterval);
    connect(&m_confirm, &QTimer::timeout, this, &Backend::confirm);

    // As long as the vendor's software waits between storing a new report rate
    // and restarting with it.
    m_restart.setSingleShot(true);
    m_restart.setInterval(500);
    connect(&m_restart, &QTimer::timeout, this, [this] {
        if (m_confirm.isActive()) {
            m_restart.start();
            return;
        }
        if (m_mouse)
            m_mouse->restart();
        m_return.start();
        m_rescan.start();
    });
    m_return.setSingleShot(true);
    m_return.setInterval(5000);
    connect(&m_return, &QTimer::timeout, this, &Backend::changed);

    connect(&m_access, &QProcess::finished, this, [this](int code) {
        // 126 is the user closing the password prompt, which is no error.
        if (code != 0 && code != 126)
            setError(Error::Access);
        m_rescan.start();
        emit changed();
    });
    connect(&m_access, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            setError(Error::Access);
            emit changed();
        }
    });

    connectMouse();
}

Backend::~Backend() {
    // A report rate waiting to start would otherwise start at the next plug-in.
    if ((m_newRate || m_restart.isActive()) && m_mouse) {
        m_restart.stop();
        m_mouse->restart();
    }
    m_access.disconnect(this);
}

QString Backend::state() const {
    if (connected())
        return "connected";
    // Coming back it has no node at first, then one without access.
    if (m_return.isActive())
        return "restarting";
    switch (m_problem) {
    case HidrawMouse::Problem::NoAccess: return "noAccess";
    case HidrawMouse::Problem::Unsupported: return "unsupported";
    default: return "missing";
    }
}

QString Backend::error() const {
    switch (m_error) {
    case Error::None: return {};
    case Error::LostContact: return tr("The mouse stopped answering. Unplug it and plug it back in.");
    case Error::NotStored: return tr("The mouse didn't keep the change. Showing what it has stored.");
    case Error::LastLeftClick: return tr("One button has to stay a left click, or the desktop can't be clicked.");
    case Error::Access: return tr("Couldn't install the access rule.");
    }
    return {};
}

void Backend::setError(Error error) {
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}

void Backend::connectMouse() {
    // The restart takes the mouse off the bus; don't race it. And while the
    // mouse is storing, it reads back as it was.
    if (m_restart.isActive())
        return;
    if (m_confirm.isActive()) {
        m_rescan.start();
        return;
    }
    if (m_mouse) {
        MouseConfig config;
        if (m_mouse->readConfig(&config) && config.isValid()) {
            if (config != m_config) {
                m_config = config;
                emit changed();
            }
            return;
        }
        m_reports.reset();
        m_mouse.reset();
    }

    HidrawMouse::Problem problem = HidrawMouse::Problem::Missing;
    std::unique_ptr<Mouse> mouse(m_open(&problem));
    MouseConfig config;
    if (!mouse || !mouse->readConfig(&config)) {
        disconnectMouse(problem == HidrawMouse::Problem::None ? HidrawMouse::Problem::Missing : problem);
        return;
    }
    // Bytes that don't add up aren't this mouse's settings: change nothing.
    if (!config.isValid()) {
        disconnectMouse(HidrawMouse::Problem::Unsupported);
        return;
    }
    m_mouse = std::move(mouse);
    m_problem = HidrawMouse::Problem::None;
    m_config = config;
    if (m_mouse->descriptor() >= 0) {
        m_reports = std::make_unique<QSocketNotifier>(m_mouse->descriptor(), QSocketNotifier::Read);
        connect(m_reports.get(), &QSocketNotifier::activated, this, [this] {
            if (m_mouse->takeReport()) {
                m_changedOnMouse = true;
                m_reread.start();
            }
        });
        // An unplugged device stays readable forever, so stop listening and look.
        auto *gone = new QSocketNotifier(m_mouse->descriptor(), QSocketNotifier::Exception, m_reports.get());
        connect(gone, &QSocketNotifier::activated, this, [this] {
            m_reports->setEnabled(false);
            m_rescan.start();
        });
    }
    backUp();
    setError(Error::None);
    emit changed();
}

void Backend::disconnectMouse(HidrawMouse::Problem problem) {
    m_confirm.stop();
    m_newRate = false;
    m_reports.reset();
    m_mouse.reset();
    m_problem = problem;
    emit changed();
}

void Backend::backUp() {
    // Once, before this app has ever changed anything.
    const QString path = m_dataDirectory + "/original.bin";
    if (QFile::exists(path) || !QDir().mkpath(m_dataDirectory))
        return;
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (file.open(QIODevice::WriteOnly) && file.write(m_config.image()) == MouseConfig::Size)
        file.commit();
}

void Backend::refresh() {
    if (!m_mouse || m_confirm.isActive())
        return;
    MouseConfig config;
    if (!m_mouse->readConfig(&config) || !config.isValid()) {
        m_rescan.start();
        return;
    }
    if (config != m_config) {
        m_config = config;
        emit changed();
    }
}

void Backend::retranslate() {
    emit changed();
    emit errorChanged();
}

// Shows the new settings at once; confirm() makes sure of them, without
// holding up the window for the time that takes.
bool Backend::apply(const MouseConfig &config) {
    if (!m_mouse->sendConfig(m_config, config)) {
        m_confirm.stop();
        showStored();
        return false;
    }
    m_newRate = m_newRate || config.reportRate() != m_config.reportRate();
    m_config = config;
    m_attempts = Mouse::StoreAttempts;
    m_changedOnMouse = false;
    m_confirm.start();
    setError(Error::None);
    emit changed();
    return true;
}

void Backend::confirm() {
    if (!m_mouse)
        return;
    if (m_mouse->hasStored(m_config)) {
        if (m_newRate)
            m_restart.start();
        m_newRate = false;
    } else if (--m_attempts > 0) {
        m_confirm.start();
    } else {
        m_newRate = false;
        showStored();
    }
}

void Backend::showStored() {
    m_undo.clear();
    m_redo.clear();
    MouseConfig stored;
    if (m_mouse->readConfig(&stored) && stored.isValid()) {
        m_config = stored;
        // A button pressed on the mouse meanwhile explains the difference.
        setError(m_changedOnMouse ? Error::None : Error::NotStored);
        emit changed();
    } else {
        setError(Error::LostContact);
        disconnectMouse(HidrawMouse::Problem::Missing);
        m_rescan.start();
    }
}

void Backend::change(const std::function<void(MouseConfig &)> &edit) {
    if (!connected())
        return;
    MouseConfig config = m_config;
    edit(config);
    if (config == m_config)
        return;
    if (!config.hasLeftClick(config.profile())) {
        setError(Error::LastLeftClick);
        return;
    }
    const MouseConfig before = m_config;
    if (apply(config)) {
        m_undo << before;
        m_redo.clear();
        emit changed();
    }
}

void Backend::undo() {
    if (!canUndo())
        return;
    // Only the settings: a DPI press on the mouse since then isn't ours.
    MouseConfig config = m_config;
    const MouseConfig before = m_config;
    config.takeSettingsFrom(m_undo.takeLast());
    if (apply(config)) {
        m_redo << before;
        emit changed();
    }
}

void Backend::redo() {
    if (!canRedo())
        return;
    MouseConfig config = m_config;
    const MouseConfig before = m_config;
    config.takeSettingsFrom(m_redo.takeLast());
    if (apply(config)) {
        m_undo << before;
        emit changed();
    }
}

QVariantList Backend::buttons() const {
    QVariantList list;
    if (!connected())
        return list;
    for (int button = 1; button <= MouseConfig::ButtonCount; ++button) {
        const auto binding = m_config.binding(m_config.profile(), button);
        const bool key = Actions::isKey(binding);
        list << QVariantMap{
            {"number", button},
            {"name", Actions::buttonName(button)},
            {"action", Actions::describe(binding)},
            {"id", Actions::id(binding)},
            {"isKey", key},
            {"modifiers", key ? int(binding[1]) : 0},
            {"usage", key ? int(binding[2] ? binding[2] : binding[3]) : 0},
        };
    }
    return list;
}

QVariantList Backend::actions() const {
    QVariantList list;
    for (const auto &action : Actions::all())
        list << QVariantMap{{"id", action.id}, {"group", action.group}, {"label", action.label}};
    return list;
}

QStringList Backend::lightModes() const {
    QStringList names;
    for (int mode = 0; mode < MouseConfig::LightModeCount; ++mode)
        names << Actions::lightModeName(mode);
    return names;
}

QVariantList Backend::stages() const {
    QVariantList list;
    if (!connected())
        return list;
    for (int stage = 0; stage < MouseConfig::StageCount; ++stage)
        list << QVariantMap{{"dpi", m_config.dpi(stage)},
                            {"color", m_config.stageColor(stage)},
                            {"used", stage < m_config.stageCount()}};
    return list;
}

QVariantList Backend::dpiSteps() const {
    QVariantList list;
    for (const int step : MouseConfig::dpiSteps())
        list << step;
    return list;
}

QVariantList Backend::reportRates() const {
    QVariantList list;
    for (const int rate : MouseConfig::reportRates())
        list << rate;
    return list;
}

void Backend::setProfile(int profile) {
    change([=](MouseConfig &config) {
        if (config.profile() != profile)
            config.setProfile(profile);
    });
}

void Backend::bindAction(int button, const QString &id) {
    if (button < 1 || button > MouseConfig::ButtonCount)
        return;
    for (const auto &action : Actions::all())
        if (action.id == id)
            change([&](MouseConfig &config) { config.setBinding(config.profile(), button, action.binding); });
}

void Backend::bindKey(int button, int modifiers, int usage) {
    if (button < 1 || button > MouseConfig::ButtonCount || (!usage && !modifiers))
        return;
    change([=](MouseConfig &config) {
        config.setBinding(config.profile(), button, MouseConfig::keyBinding(modifiers, usage));
    });
}

void Backend::resetButtons() {
    change([](MouseConfig &config) { config.resetBindings(config.profile()); });
}

void Backend::setLightMode(int mode) {
    change([=](MouseConfig &config) { config.setLightMode(mode); });
}

void Backend::setLightSpeed(int speed) {
    change([=](MouseConfig &config) { config.setLightSpeed(speed); });
}

void Backend::setFullBrightness(bool full) {
    change([=](MouseConfig &config) { config.setFullBrightness(full); });
}

void Backend::setStage(int stage) {
    change([=](MouseConfig &config) { config.setStage(stage); });
}

void Backend::setStageCount(int count) {
    change([=](MouseConfig &config) { config.setStageCount(count); });
}

void Backend::setDpi(int stage, int dpi) {
    change([=](MouseConfig &config) { config.setDpi(stage, dpi); });
}

void Backend::setStageColor(int stage, const QColor &color) {
    change([=](MouseConfig &config) { config.setStageColor(stage, color); });
}

void Backend::setReportRate(int hertz) {
    change([=](MouseConfig &config) { config.setReportRate(hertz); });
}

void Backend::requestAccess() {
    if (askingAccess())
        return;
    QFile rule(":/70-my-mouse-control.rules");
    if (!rule.open(QIODevice::ReadOnly))
        return;
    m_access.start("pkexec", {"/bin/sh", "-c", installRule});
    m_access.write(rule.readAll());
    m_access.closeWriteChannel();
    emit changed();
}

int Backend::keyUsage(int qtKey, int nativeScanCode) const {
    return Keys::usageFromPress(qtKey, quint32(nativeScanCode));
}

QString Backend::describeKey(int modifiers, int usage) const {
    return Keys::describe(modifiers, usage);
}
