#include "mouseconfig.h"

namespace {

// The buttons as numbered on the drawing, and the slot each has in the EEPROM:
// left, right, wheel, forward, back, DPI+, DPI-, fire, thumb.
constexpr std::array<int, MouseConfig::ButtonCount> slots_{0, 3, 6, 4, 1, 5, 8, 2, 7};

constexpr std::array<MouseConfig::Binding, MouseConfig::ButtonCount> defaults{{
    {0x01, 0x01, 0x00, 0x00}, // left click
    {0x01, 0x02, 0x00, 0x00}, // right click
    {0x01, 0x04, 0x00, 0x00}, // middle click
    {0x01, 0x10, 0x00, 0x00}, // forward
    // The last byte makes it a pair: held with the right button (2), it
    // steps through the light modes.
    {0x01, 0x08, 0x00, 0x02}, // back
    {0x09, 0x01, 0x00, 0x00}, // DPI up
    {0x09, 0x02, 0x00, 0x00}, // DPI down
    {0x06, 0x92, 0x00, 0x3c}, // rapid fire
    {0x05, 0x01, 0x00, 0x00}, // sniper
}};

} // namespace

quint8 MouseConfig::checksum(const QByteArray &bytes) {
    quint8 sum = 0;
    for (const char byte : bytes)
        sum += quint8(byte);
    return sum ^ 0x5a;
}

bool MouseConfig::sectionIsValid(const Section &section) const {
    return checksum(m_image.mid(section.start, section.length)) == at(section.start + section.length);
}

void MouseConfig::seal(const Section &section) {
    set(section.start + section.length, checksum(m_image.mid(section.start, section.length)));
}

bool MouseConfig::isValid() const {
    if (m_image.size() != Size || !m_image.startsWith(QByteArray::fromHex("1bcf08b8")))
        return false;
    for (const Section &buttons : Buttons)
        if (!sectionIsValid(buttons))
            return false;
    return sectionIsValid(General) && sectionIsValid(State) && sectionIsValid(Light);
}

int MouseConfig::profile() const {
    return qMin(at(ActiveProfile) & 0x0f, ProfileCount - 1);
}

void MouseConfig::setProfile(int profile) {
    if (profile < 0 || profile >= ProfileCount)
        return;
    // The high half picks one of the vendor's recoil macros for the game
    // profile, 0 being the first of them and 0xf none. With macro 0 picked by
    // mistake the mouse stopped answering until it was unplugged, so it is
    // always none, as it is for the mouse's own profile button (07 81 f0).
    set(ActiveProfile, profile == 0 ? 0 : quint8(0xf0 | profile));
    seal(State);
}

int MouseConfig::bindingAddress(int profile, int button) {
    return Buttons[size_t(profile)].start + slots_[size_t(button - 1)] * 4;
}

MouseConfig::Binding MouseConfig::binding(int profile, int button) const {
    const int address = bindingAddress(profile, button);
    return {at(address), at(address + 1), at(address + 2), at(address + 3)};
}

void MouseConfig::setBinding(int profile, int button, const Binding &binding) {
    const int address = bindingAddress(profile, button);
    for (int i = 0; i < 4; ++i)
        set(address + i, binding[size_t(i)]);
    seal(Buttons[size_t(profile)]);
}

MouseConfig::Binding MouseConfig::defaultBinding(int, int button) {
    return defaults[size_t(button - 1)];
}

void MouseConfig::resetBindings(int profile) {
    for (int button = 1; button <= ButtonCount; ++button)
        setBinding(profile, button, defaultBinding(profile, button));
}

bool MouseConfig::hasLeftClick(int profile) const {
    for (int button = 1; button <= ButtonCount; ++button)
        if (const Binding bound = binding(profile, button); bound[0] == 0x01 && bound[1] == 0x01)
            return true;
    return false;
}

MouseConfig::Binding MouseConfig::keyBinding(int modifiers, int usage) {
    return {0x02, quint8(modifiers & 0x0f), quint8(usage), 0x00};
}

int MouseConfig::lightMode() const {
    return qBound(0, (at(LightMode) & 0x0f) - 1, LightModeCount - 1);
}

void MouseConfig::setLightMode(int mode) {
    set(LightMode, quint8(0x81 + qBound(0, mode, LightModeCount - 1)));
    seal(State);
}

int MouseConfig::lightSpeed() const {
    return qBound(0, 7 - at(LightSpeed), SpeedCount - 1);
}

void MouseConfig::setLightSpeed(int speed) {
    set(LightSpeed, quint8(7 - qBound(0, speed, SpeedCount - 1)));
    seal(Light);
}

bool MouseConfig::fullBrightness() const {
    return at(LightLevel) & 0x80;
}

void MouseConfig::setFullBrightness(bool full) {
    set(LightLevel, quint8(full ? at(LightLevel) | 0x80 : at(LightLevel) & 0x7f));
    seal(Light);
}

const QList<int> &MouseConfig::dpiSteps() {
    static const QList<int> steps{200, 400, 600, 800, 1000, 1200, 1600, 2000, 2400, 3200, 4800, 6400};
    return steps;
}

int MouseConfig::stageCount() const {
    return qBound(1, at(StageMax) + 1, StageCount);
}

void MouseConfig::setStageCount(int count) {
    set(StageMax, quint8(qBound(1, count, StageCount) - 1));
    seal(General);
    if (stage() >= stageCount())
        setStage(stageCount() - 1);
}

int MouseConfig::stage() const {
    return qMin<int>(at(ActiveStage), StageCount - 1);
}

void MouseConfig::setStage(int stage) {
    set(ActiveStage, quint8(qBound(0, stage, stageCount() - 1)));
    seal(State);
}

int MouseConfig::dpi(int stage) const {
    // Two stages to a byte, the first in the low half.
    const int step = (at(StageValues + stage / 2) >> (stage % 2 * 4)) & 0x0f;
    return dpiSteps().value(step, dpiSteps().last());
}

void MouseConfig::setDpi(int stage, int dpi) {
    const int step = int(dpiSteps().indexOf(dpi));
    if (step < 0 || stage < 0 || stage >= StageCount)
        return;
    const int shift = stage % 2 * 4;
    const int address = StageValues + stage / 2;
    set(address, quint8((at(address) & ~(0x0f << shift)) | step << shift));
    seal(General);
}

QColor MouseConfig::stageColor(int stage) const {
    const int address = StageColors + stage * 3;
    return QColor(at(address), at(address + 1), at(address + 2));
}

void MouseConfig::setStageColor(int stage, const QColor &color) {
    if (stage < 0 || stage >= StageCount || !color.isValid())
        return;
    const int address = StageColors + stage * 3;
    set(address, quint8(color.red()));
    set(address + 1, quint8(color.green()));
    set(address + 2, quint8(color.blue()));
    seal(General);
}

const QList<int> &MouseConfig::reportRates() {
    static const QList<int> rates{125, 250, 500, 1000};
    return rates;
}

int MouseConfig::reportRate() const {
    return reportRates().at((at(RateBits) >> 4) & 3);
}

void MouseConfig::setReportRate(int hertz) {
    const int index = int(reportRates().indexOf(hertz));
    if (index < 0)
        return;
    set(RateBits, quint8((at(RateBits) & ~0x30) | index << 4));
    set(RateFlag, quint8(index ? at(RateFlag) | 0x08 : at(RateFlag) & ~0x08));
    seal(General);
}

void MouseConfig::takeSettingsFrom(const MouseConfig &other) {
    for (int profile = 0; profile < ProfileCount; ++profile)
        for (int button = 1; button <= ButtonCount; ++button)
            setBinding(profile, button, other.binding(profile, button));
    setLightMode(other.lightMode());
    setLightSpeed(other.lightSpeed());
    setFullBrightness(other.fullBrightness());
    for (int stage = 0; stage < StageCount; ++stage) {
        setDpi(stage, other.dpi(stage));
        setStageColor(stage, other.stageColor(stage));
    }
    setStageCount(other.stageCount());
    setStage(other.stage());
    setReportRate(other.reportRate());
    if (profile() != other.profile())
        setProfile(other.profile());
    m_image.replace(ProfileExtras, 4, other.m_image.mid(ProfileExtras, 4));
    seal(State);
}
