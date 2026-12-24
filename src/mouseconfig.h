#pragma once

#include <QByteArray>
#include <QColor>
#include <QList>
#include <QString>

#include <array>

// The settings a 2E MG330 (Sunplus SPCP6651) keeps in its first kilobyte of
// EEPROM, as an image in memory: reading a setting looks at the bytes, changing
// one edits them and the section's checksum. Nothing here touches the mouse.
// docs/protocol.md describes the layout.
class MouseConfig {
public:
    static constexpr int Size = 0x400;
    static constexpr int ButtonCount = 9;
    static constexpr int ProfileCount = 2;
    static constexpr int StageCount = 6;
    static constexpr int LightModeCount = 7;
    static constexpr int LightOff = 6;
    static constexpr int SpeedCount = 8;

    // Where things are. A section ends with a checksum of what's before it.
    struct Section {
        int start;
        int length; // without the checksum byte
    };
    static constexpr Section General{0x000, 0xa3};
    static constexpr Section State{0x0a4, 0x1b};
    static constexpr std::array<Section, 3> Buttons{{{0x0c0, 0x30}, {0x0f1, 0x30}, {0x122, 0x30}}};
    static constexpr Section Light{0x3f8, 0x07};

    enum Address {
        RateBits = 0x004,
        RateFlag = 0x008,
        StageMax = 0x02b,
        StageValues = 0x02c,
        StageColors = 0x057,
        ActiveProfile = 0x0a4,
        LightMode = 0x0a5,
        ActiveStage = 0x0a6,
        ProfileExtras = 0x0a7,
        LightSpeed = 0x3f8,
        LightLevel = 0x3f9,
    };

    using Binding = std::array<quint8, 4>;
    enum Modifier { Ctrl = 1, Shift = 2, Alt = 4, Super = 8 };

    MouseConfig() = default;
    explicit MouseConfig(const QByteArray &image) : m_image(image) {}

    const QByteArray &image() const { return m_image; }
    // The right size, for this mouse, and every checksum right.
    bool isValid() const;
    bool operator==(const MouseConfig &other) const { return m_image == other.m_image; }
    bool operator!=(const MouseConfig &other) const { return !(*this == other); }

    // Profiles, buttons (numbered 1 to 9) and stages count from the mouse's
    // own order; profiles and stages start at 0.
    int profile() const;
    void setProfile(int profile);

    Binding binding(int profile, int button) const;
    void setBinding(int profile, int button, const Binding &binding);
    void resetBindings(int profile);
    bool hasLeftClick(int profile) const;
    static Binding defaultBinding(int profile, int button);
    static Binding keyBinding(int modifiers, int usage);

    int lightMode() const;
    void setLightMode(int mode);
    int lightSpeed() const; // 0 slow to 7 fast
    void setLightSpeed(int speed);
    bool fullBrightness() const;
    void setFullBrightness(bool full);

    static const QList<int> &dpiSteps();
    int stageCount() const;
    void setStageCount(int count);
    int stage() const;
    void setStage(int stage);
    int dpi(int stage) const;
    void setDpi(int stage, int dpi);
    QColor stageColor(int stage) const;
    void setStageColor(int stage, const QColor &color);

    static const QList<int> &reportRates();
    int reportRate() const;
    void setReportRate(int hertz);

    // Takes the settings above from another image, and leaves everything else
    // (the USB identity, macros, the firmware patch) as this mouse has it.
    void takeSettingsFrom(const MouseConfig &other);

    static quint8 checksum(const QByteArray &bytes);

private:
    quint8 at(int address) const { return quint8(m_image[address]); }
    void set(int address, quint8 value) { m_image[address] = char(value); }
    bool sectionIsValid(const Section &section) const;
    void seal(const Section &section);
    static int bindingAddress(int profile, int button);

    QByteArray m_image;
};
