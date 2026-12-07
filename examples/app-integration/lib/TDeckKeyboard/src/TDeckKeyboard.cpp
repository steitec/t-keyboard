#include "TDeckKeyboard.h"

namespace {
constexpr uint8_t kCmdBrightness = 0x01;
constexpr uint8_t kCmdModeKey = 0x04;
constexpr uint8_t kCmdSleep = 0x05;
constexpr uint8_t kCmdWake = 0x06;
constexpr uint8_t kCmdModeEvent = 0x07;
constexpr uint8_t kCmdVersion = 0x08;
constexpr uint8_t kVersionMagic = 0xC3;
constexpr uint8_t kOverflow = 0x7F;
constexpr uint8_t kReleased = 0x80;

// Key numbers (col * 7 + row) of the special keys
constexpr uint8_t kKeySym = 2, kKeyAlt = 4, kKeyLShift = 13, kKeyRShift = 17;
constexpr uint8_t kKeyEnter = 24, kKeyBackspace = 31;

// Characters by key number, same as the original firmware (0 = no character)
const char kBase[35] = {
    'q', 'w', 0, 'a', 0, ' ', 0,      // SYM, ALT, Mic
    'e', 's', 'd', 'p', 'x', 'z', 0,  // left Shift
    'r', 'g', 't', 0, 'v', 'c', 'f',  // right Shift
    'u', 'h', 'y', 0, 'b', 'n', 'j',  // Enter
    'o', 'l', 'i', 0, '$', 'm', 'k',  // Backspace
};
const char kSymbol[35] = {
    '#', '1', 0, '*', 0, 0, '0',
    '2', '4', '5', '@', '8', '7', 0,
    '3', '/', '(', 0, '?', '9', '6',
    '_', ':', ')', 0, '!', ',', ';',
    '+', '"', '-', 0, 0, '.', '\'',
};
}  // namespace

bool TDeckKeyboard::begin(TwoWire& wire) {
    wire_ = &wire;
    wire_->beginTransmission(kAddress);
    if (wire_->endTransmission() != 0) return false;

    // Version query. Always end the write with a STOP before reading.
    send(kCmdVersion);
    uint8_t reply[2] = {};
    if (wire_->requestFrom(kAddress, (uint8_t)2) == 2) {
        reply[0] = wire_->read();
        reply[1] = wire_->read();
    }
    // The original firmware ignores 0x08 and answers with a character or 0x00, never 0xC3.
    newFirmware_ = reply[0] == kVersionMagic && reply[1] >= 1;

    send(newFirmware_ ? kCmdModeEvent : kCmdModeKey);
    return true;
}

bool TDeckKeyboard::poll(Event& ev) {
    if (wire_->requestFrom(kAddress, (uint8_t)1) != 1) return false;
    const uint8_t b = wire_->read();
    if (b == 0) return false;

    if (!newFirmware_) {  // original firmware: b is a character
        ev = {kNoKey, true, static_cast<char>(b)};
        return true;
    }
    if (b == kOverflow) {
        // Events were lost: start again. 0x07 reports every key held right now.
        held_ = 0;
        send(kCmdModeEvent);
        return false;
    }
    const uint8_t key = (b & 0x7F) - 1;
    if (key >= 35) return false;
    const bool pressed = !(b & kReleased);
    if (pressed) held_ |= 1ull << key;
    else held_ &= ~(1ull << key);
    ev = {key, pressed, pressed ? charFor(key) : static_cast<char>(0)};
    return true;
}

char TDeckKeyboard::charFor(uint8_t key) const {
    if (key == kKeyEnter) return '\r';
    if (key == kKeyBackspace) return '\b';
    if (isHeld(kKeyAlt)) return 0;  // ALT combinations: the app decides (see isHeld)
    char c = isHeld(kKeySym) ? kSymbol[key] : kBase[key];
    if (c >= 'a' && c <= 'z' && (isHeld(kKeyLShift) || isHeld(kKeyRShift))) c -= 32;
    return c;
}

void TDeckKeyboard::setBrightness(uint8_t duty) {
    brightness_ = duty;
    // New firmware while asleep: only stores the value for wake(). Original firmware has no
    // sleep, so don't switch the light on behind the screen's back.
    if (newFirmware_ || !asleep_) send(kCmdBrightness, duty);
}

void TDeckKeyboard::sleep() {
    if (asleep_) return;
    asleep_ = true;
    if (newFirmware_) send(kCmdSleep);
    else send(kCmdBrightness, 0);  // fallback: switch off, wake() sets it again
}

void TDeckKeyboard::wake() {
    if (!asleep_) return;
    asleep_ = false;
    if (newFirmware_) send(kCmdWake);
    else send(kCmdBrightness, brightness_);
}

void TDeckKeyboard::send(uint8_t cmd) {
    wire_->beginTransmission(kAddress);
    wire_->write(cmd);
    wire_->endTransmission();  // STOP – required before the next read
}

void TDeckKeyboard::send(uint8_t cmd, uint8_t arg) {
    wire_->beginTransmission(kAddress);
    wire_->write(cmd);
    wire_->write(arg);
    wire_->endTransmission();
}
