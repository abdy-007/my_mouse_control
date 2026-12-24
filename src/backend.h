#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QSocketNotifier>
#include <QTimer>
#include <QVariantList>

#include <functional>
#include <memory>

#include "mouse.h"

// The mouse as the window sees it. Every setting shown comes from the bytes
// last read, and every change goes to the mouse at once and is read back.
class Backend : public QObject {
    Q_OBJECT
    // "connected", "restarting", "missing", "noAccess" or "unsupported"
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool askingAccess READ askingAccess NOTIFY changed)
    Q_PROPERTY(int profile READ profile NOTIFY changed)
    Q_PROPERTY(QVariantList buttons READ buttons NOTIFY changed)
    Q_PROPERTY(QVariantList actions READ actions NOTIFY changed)
    Q_PROPERTY(QStringList lightModes READ lightModes NOTIFY changed)
    Q_PROPERTY(int lightMode READ lightMode NOTIFY changed)
    Q_PROPERTY(int lightSpeed READ lightSpeed NOTIFY changed)
    Q_PROPERTY(bool fullBrightness READ fullBrightness NOTIFY changed)
    Q_PROPERTY(QVariantList stages READ stages NOTIFY changed)
    Q_PROPERTY(int stage READ stage NOTIFY changed)
    Q_PROPERTY(int stageCount READ stageCount NOTIFY changed)
    Q_PROPERTY(QVariantList dpiSteps READ dpiSteps CONSTANT)
    Q_PROPERTY(QVariantList reportRates READ reportRates CONSTANT)
    Q_PROPERTY(int reportRate READ reportRate NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)

public:
    using Opener = std::function<Mouse *(HidrawMouse::Problem *)>;

    // Tests pass a simulated mouse and a temp directory for the backup.
    explicit Backend(Opener opener = &HidrawMouse::open, const QString &dataDirectory = {}, QObject *parent = nullptr);
    ~Backend() override;

    QString state() const;
    QString error() const;
    bool askingAccess() const { return m_access.state() != QProcess::NotRunning; }
    int profile() const { return connected() ? m_config.profile() : 0; }
    QVariantList buttons() const;
    QVariantList actions() const;
    QStringList lightModes() const;
    int lightMode() const { return connected() ? m_config.lightMode() : 0; }
    int lightSpeed() const { return connected() ? m_config.lightSpeed() : 0; }
    bool fullBrightness() const { return connected() && m_config.fullBrightness(); }
    QVariantList stages() const;
    int stage() const { return connected() ? m_config.stage() : 0; }
    int stageCount() const { return connected() ? m_config.stageCount() : 0; }
    QVariantList dpiSteps() const;
    QVariantList reportRates() const;
    int reportRate() const { return connected() ? m_config.reportRate() : 0; }
    bool canUndo() const { return connected() && !m_undo.isEmpty(); }
    bool canRedo() const { return connected() && !m_redo.isEmpty(); }

    Q_INVOKABLE void setProfile(int profile);
    Q_INVOKABLE void bindAction(int button, const QString &id);
    Q_INVOKABLE void bindKey(int button, int modifiers, int usage);
    Q_INVOKABLE void resetButtons();
    Q_INVOKABLE void setLightMode(int mode);
    Q_INVOKABLE void setLightSpeed(int speed);
    Q_INVOKABLE void setFullBrightness(bool full);
    Q_INVOKABLE void setStage(int stage);
    Q_INVOKABLE void setStageCount(int count);
    Q_INVOKABLE void setDpi(int stage, int dpi);
    Q_INVOKABLE void setStageColor(int stage, const QColor &color);
    Q_INVOKABLE void setReportRate(int hertz);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    // Installs the udev rule, through the desktop's own password prompt.
    Q_INVOKABLE void requestAccess();
    Q_INVOKABLE int keyUsage(int qtKey, int nativeScanCode) const;
    Q_INVOKABLE QString describeKey(int modifiers, int usage) const;

public slots:
    void refresh();
    void retranslate();

signals:
    void changed();
    void errorChanged();

private:
    enum class Error { None, LostContact, NotStored, LastLeftClick, Access };

    bool connected() const { return m_mouse != nullptr; }
    void connectMouse();
    void disconnectMouse(HidrawMouse::Problem problem);
    void change(const std::function<void(MouseConfig &)> &edit);
    bool apply(const MouseConfig &config);
    void confirm();
    void showStored();
    void setError(Error error);
    void backUp();

    Opener m_open;
    QString m_dataDirectory;
    std::unique_ptr<Mouse> m_mouse;
    std::unique_ptr<QSocketNotifier> m_reports;
    HidrawMouse::Problem m_problem = HidrawMouse::Problem::Missing;
    MouseConfig m_config;
    QList<MouseConfig> m_undo, m_redo;
    Error m_error = Error::None;
    QFileSystemWatcher m_devices;
    QTimer m_rescan;
    QTimer m_reread;
    QTimer m_restart;
    // Runs while a restarted mouse is expected back.
    QTimer m_return;
    // Runs while the mouse is still storing what was sent.
    QTimer m_confirm;
    int m_attempts = 0;
    bool m_newRate = false;
    bool m_changedOnMouse = false;
    QProcess m_access;
};
