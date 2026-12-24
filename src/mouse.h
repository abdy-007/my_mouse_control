#pragma once

#include <QByteArray>
#include <QString>

#include "mouseconfig.h"

// One mouse to talk to: the real one over hidraw, or a simulated one in the
// tests and the demo. Every call answers false when the mouse doesn't.
class Mouse {
public:
    virtual ~Mouse() = default;

    // The file descriptor its own reports arrive on, or -1.
    virtual int descriptor() const { return -1; }
    // True for a report that says a setting was changed on the mouse itself.
    virtual bool takeReport() { return false; }

    virtual bool readEeprom(int address, int length, QByteArray *bytes) = 0;
    virtual bool writeEeprom(int address, const QByteArray &bytes) = 0;
    // One to three bytes below 0xc0. The mouse uses them at once, and stores
    // them with a new checksum in its own time, up to a second later.
    virtual bool writeRegister(int address, const QByteArray &bytes) = 0;
    virtual bool writeRam(int address, quint8 value) = 0;
    // Drops off the bus and comes back, which is how a new report rate starts.
    virtual bool restart() = 0;

    bool readConfig(MouseConfig *config);
    // Sends only what differs between the two. It isn't stored until
    // hasStored() says so; ask every StoreInterval, up to StoreAttempts times.
    bool sendConfig(const MouseConfig &from, const MouseConfig &to);
    bool hasStored(const MouseConfig &config);

    static constexpr int StoreInterval = 250;
    static constexpr int StoreAttempts = 10;
};

// The mouse's vendor interface in /dev, over feature reports 0x40 and 0x41.
class HidrawMouse : public Mouse {
public:
    enum class Problem { None, Missing, NoAccess, Unsupported };

    // The hidraw node to talk to, or nothing when no such mouse is plugged in.
    static QString find(const QString &sysfs = "/sys/class/hidraw");
    static HidrawMouse *open(Problem *problem);
    ~HidrawMouse() override;

    int descriptor() const override { return m_descriptor; }
    bool takeReport() override;
    bool readEeprom(int address, int length, QByteArray *bytes) override;
    bool writeEeprom(int address, const QByteArray &bytes) override;
    bool writeRegister(int address, const QByteArray &bytes) override;
    bool writeRam(int address, quint8 value) override;
    bool restart() override;

private:
    explicit HidrawMouse(int descriptor) : m_descriptor(descriptor) {}
    bool command(std::initializer_list<int> bytes);
    bool send(const QByteArray &report);
    bool receive(QByteArray *payload);

    int m_descriptor;
};

// A mouse in memory that behaves as the real one was seen to.
class SimulatedMouse : public Mouse {
public:
    SimulatedMouse();

    bool readEeprom(int address, int length, QByteArray *bytes) override;
    bool writeEeprom(int address, const QByteArray &bytes) override;
    bool writeRegister(int address, const QByteArray &bytes) override;
    bool writeRam(int address, quint8 value) override;
    bool restart() override;

    QByteArray eeprom;
    int writes = 0;
    int restarts = 0;
    bool unplugged = false;
    // Accepts writes and forgets them, as a failing EEPROM would.
    bool forgetful = false;

private:
    // The real one goes on reading back the old registers for a while.
    QByteArray m_old;
    int m_oldReads = 0;
};
