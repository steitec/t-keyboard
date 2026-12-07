#pragma once
#include <stddef.h>
#include <stdint.h>
#include "Backlight.h"
#include "Matrix.h"
#include "RingQueue.h"

namespace kb {

enum class Mode : uint8_t { Key, Raw, Event };

// I2C commands (0x01-0x04 as in the original firmware)
constexpr uint8_t kCmdBrightness = 0x01;
constexpr uint8_t kCmdAltBBrightness = 0x02;
constexpr uint8_t kCmdModeRaw = 0x03;
constexpr uint8_t kCmdModeKey = 0x04;
constexpr uint8_t kCmdSleep = 0x05;
constexpr uint8_t kCmdWake = 0x06;
constexpr uint8_t kCmdModeEvent = 0x07;
constexpr uint8_t kCmdVersion = 0x08;

constexpr uint8_t kVersionMagic = 0xC3;
constexpr uint8_t kProtocolVersion = 0x01;
constexpr uint8_t kOverflowMarker = 0x7F;
constexpr uint8_t kEventRelease = 0x80;
constexpr size_t kMaxResponse = 5;

// The keyboard's I2C protocol, independent of hardware. Callers serialize access.
class Protocol {
public:
    void onReceive(const uint8_t* data, size_t len);  // master write
    size_t onRequest(uint8_t* out);                  // master read: fills out, returns length
    void onScan(const MatrixState stable);           // debounced state changed
    Mode mode() const { return mode_; }
    const Backlight& backlight() const { return backlight_; }

private:
    using Queue = RingQueue<32>;

    void setMode(Mode m);
    void pushEvent(uint8_t ev);

    Mode mode_ = Mode::Key;
    Backlight backlight_;
    Queue queue_;
    bool overflowMarked_ = false;
    bool versionPending_ = false;
    uint8_t last_[kCols] = {};
};

}  // namespace kb
