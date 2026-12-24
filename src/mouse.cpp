#include "mouse.h"

#include <QDir>
#include <QFile>

#include <cerrno>
#include <fcntl.h>
#include <linux/hidraw.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {

// The first byte after report id 0x40.
enum Command { WriteRam = 0x01, WriteRegister = 0x05, WriteEeprom = 0x07, ReadEeprom = 0x09, ChipId = 0x0d, Restart = 0x0e };

constexpr int Payload = 7;
// Where the running firmware keeps its copy of the light settings.
constexpr int LightRam = 0x07c4;

QByteArray fileContents(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

bool Mouse::readConfig(MouseConfig *config) {
    QByteArray image;
    if (!readEeprom(0, MouseConfig::Size, &image))
        return false;
    *config = MouseConfig(image);
    return true;
}

bool Mouse::hasStored(const MouseConfig &config) {
    MouseConfig stored;
    return readConfig(&stored) && stored == config;
}

bool Mouse::sendConfig(const MouseConfig &from, const MouseConfig &to) {
    // Everything outside the sections below (above all the firmware patch from
    // 0x3f0 on) stays untouched, so a bad image can't be written at all.
    if (!from.isValid() || !to.isValid())
        return false;
    const QByteArray &before = from.image();
    const QByteArray &after = to.image();
    const auto differs = [&](int start, int length) { return before.mid(start, length) != after.mid(start, length); };

    // The rest of the state comes before the profile, as the vendor's software
    // has it, so walk the state section with 0xa4 left for last.
    QList<int> addresses;
    for (int address = 0; address < MouseConfig::General.length; ++address)
        addresses << address;
    for (int address = MouseConfig::ActiveProfile + 1; address < MouseConfig::State.start + MouseConfig::State.length; ++address)
        addresses << address;
    addresses << MouseConfig::ActiveProfile;
    for (qsizetype i = 0; i < addresses.size();) {
        const int address = addresses[i];
        int length = 0;
        while (length < 3 && i + length < addresses.size() && addresses[i + length] == address + length
               && before[address + length] != after[address + length])
            ++length;
        if (length && !writeRegister(address, after.mid(address, length)))
            return false;
        i += qMax(1, length);
    }

    // New DPI values take effect when the mouse next changes stage.
    if (differs(MouseConfig::StageMax, 5)) {
        const char stage = after[MouseConfig::ActiveStage];
        if (!writeRegister(MouseConfig::ActiveStage, QByteArray(1, char(stage ? stage - 1 : 1)))
            || !writeRegister(MouseConfig::ActiveStage, QByteArray(1, stage)))
            return false;
    }

    bool buttonsChanged = false;
    for (const auto &buttons : MouseConfig::Buttons) {
        if (!differs(buttons.start, buttons.length + 1))
            continue;
        if (!writeEeprom(buttons.start, after.mid(buttons.start, buttons.length + 1)))
            return false;
        buttonsChanged = true;
    }
    // The mouse reads the buttons from the EEPROM when its profile changes.
    if (buttonsChanged
        && (!writeRegister(MouseConfig::ActiveProfile, QByteArray(1, 0x0f))
            || !writeRegister(MouseConfig::ActiveProfile, after.mid(MouseConfig::ActiveProfile, 1))))
        return false;

    if (differs(MouseConfig::Light.start, MouseConfig::Light.length + 1)) {
        if (!writeEeprom(MouseConfig::Light.start, after.mid(MouseConfig::Light.start, MouseConfig::Light.length + 1))
            || !writeRam(LightRam, quint8(after[MouseConfig::LightSpeed]))
            || !writeRam(LightRam + 1, quint8(after[MouseConfig::LightLevel])))
            return false;
    }
    return true;
}

QString HidrawMouse::find(const QString &sysfs) {
    for (const QString &name : QDir(sysfs).entryList({"hidraw*"}, QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name)) {
        const QString device = sysfs + '/' + name + "/device/";
        // The mouse has a plain interface too; the one with the settings is
        // the one that describes feature reports 0x40 and 0x41.
        const QByteArray descriptor = fileContents(device + "report_descriptor");
        if (fileContents(device + "uevent").contains("HID_ID=0003:00001BCF:000008B8") && descriptor.contains("\x85\x40")
            && descriptor.contains("\x85\x41"))
            return "/dev/" + name;
    }
    return {};
}

HidrawMouse *HidrawMouse::open(Problem *problem) {
    const QString path = find();
    if (path.isEmpty()) {
        *problem = Problem::Missing;
        return nullptr;
    }
    const int descriptor = ::open(QFile::encodeName(path).constData(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (descriptor < 0) {
        *problem = errno == EACCES || errno == EPERM ? Problem::NoAccess : Problem::Missing;
        return nullptr;
    }
    auto *mouse = new HidrawMouse(descriptor);
    // Later chips of the family (0x60 and up) lay their EEPROM out differently.
    QByteArray chip;
    if (!mouse->command({ChipId}) || !mouse->receive(&chip) || quint8(chip[0]) < 0x3f || quint8(chip[0]) >= 0x60
        || chip[1] != 0x3a) {
        delete mouse;
        *problem = Problem::Unsupported;
        return nullptr;
    }
    *problem = Problem::None;
    return mouse;
}

HidrawMouse::~HidrawMouse() {
    ::close(m_descriptor);
}

bool HidrawMouse::takeReport() {
    char report[64];
    bool changed = false;
    for (ssize_t length; (length = ::read(m_descriptor, report, sizeof report)) > 0;)
        changed = changed || (length >= 4 && report[0] == 0x42 && report[3] == 0);
    return changed;
}

bool HidrawMouse::send(const QByteArray &report) {
    QByteArray buffer = report;
    return ::ioctl(m_descriptor, HIDIOCSFEATURE(buffer.size()), buffer.data()) >= 0;
}

bool HidrawMouse::command(std::initializer_list<int> bytes) {
    QByteArray report(1, 0x40);
    for (const int byte : bytes)
        report += char(byte);
    return send(report.leftJustified(1 + Payload, 0));
}

bool HidrawMouse::receive(QByteArray *payload) {
    QByteArray buffer(1 + Payload, 0);
    buffer[0] = 0x41;
    if (::ioctl(m_descriptor, HIDIOCGFEATURE(buffer.size()), buffer.data()) < buffer.size())
        return false;
    *payload = buffer.mid(1);
    return true;
}

bool HidrawMouse::readEeprom(int address, int length, QByteArray *bytes) {
    bytes->clear();
    if (!command({ReadEeprom, address >> 8, address & 0xff, length >> 8, length & 0xff}))
        return false;
    while (bytes->size() < length) {
        QByteArray payload;
        if (!receive(&payload))
            return false;
        *bytes += payload;
    }
    bytes->truncate(length);
    return true;
}

bool HidrawMouse::writeEeprom(int address, const QByteArray &bytes) {
    const int length = int(bytes.size());
    if (!command({WriteEeprom, address >> 8, address & 0xff, length >> 8, length & 0xff}))
        return false;
    for (int sent = 0; sent < length; sent += Payload)
        if (!send(QByteArray(1, 0x41) + bytes.mid(sent, Payload).leftJustified(Payload, char(0xff))))
            return false;
    return true;
}

bool HidrawMouse::writeRegister(int address, const QByteArray &bytes) {
    const auto byte = [&](int i) { return i < bytes.size() ? quint8(bytes[i]) : 0; };
    return command({WriteRegister, 0, address, byte(0), byte(1), byte(2), int(bytes.size())});
}

bool HidrawMouse::writeRam(int address, quint8 value) {
    return command({WriteRam, address >> 8, address & 0xff, value});
}

bool HidrawMouse::restart() {
    return command({Restart});
}

SimulatedMouse::SimulatedMouse() : eeprom(MouseConfig::Size, 0) {
    eeprom.replace(0, 12, QByteArray::fromHex("1bcf08b8bf1f7f4faf203529"));
    eeprom[MouseConfig::StageMax] = 5;
    eeprom[MouseConfig::LightLevel] = 0x04;
    for (const auto &section : MouseConfig::Buttons)
        eeprom[section.start + section.length] = 0x5a;
    MouseConfig config(eeprom);
    for (int profile = 0; profile < MouseConfig::ProfileCount; ++profile)
        config.resetBindings(profile);
    const QList<int> dpis{800, 1600, 2400, 3200, 4800, 6400};
    const QStringList colors{"#ff0000", "#00ff00", "#0000ff", "#ffff00", "#00ffff", "#ff00ff"};
    for (int stage = 0; stage < MouseConfig::StageCount; ++stage) {
        config.setDpi(stage, dpis[stage]);
        config.setStageColor(stage, QColor(colors[stage]));
    }
    config.setStage(1);
    config.setLightMode(1);
    config.setLightSpeed(5);
    config.setFullBrightness(true);
    eeprom = config.image();
}

bool SimulatedMouse::readEeprom(int address, int length, QByteArray *bytes) {
    QByteArray image = eeprom;
    if (m_oldReads > 0) {
        --m_oldReads;
        image.replace(0, m_old.size(), m_old);
    }
    *bytes = image.mid(address, length);
    return !unplugged;
}

bool SimulatedMouse::writeEeprom(int address, const QByteArray &bytes) {
    ++writes;
    if (!unplugged && !forgetful)
        eeprom.replace(address, bytes.size(), bytes);
    return !unplugged;
}

bool SimulatedMouse::writeRegister(int address, const QByteArray &bytes) {
    if (m_oldReads == 0)
        m_old = eeprom.left(MouseConfig::State.start + MouseConfig::State.length + 1);
    m_oldReads = 2;
    if (!writeEeprom(address, bytes))
        return false;
    // A recoil macro picked in the game profile hangs the mouse.
    if ((quint8(eeprom[MouseConfig::ActiveProfile]) & 0x0f) == 1 && quint8(eeprom[MouseConfig::ActiveProfile]) != 0xf1)
        unplugged = true;
    if (!forgetful)
        for (const auto &section : {MouseConfig::General, MouseConfig::State})
            eeprom[section.start + section.length]
                = char(MouseConfig::checksum(eeprom.mid(section.start, section.length)));
    return true;
}

bool SimulatedMouse::writeRam(int, quint8) {
    return !unplugged;
}

bool SimulatedMouse::restart() {
    ++restarts;
    return !unplugged;
}
