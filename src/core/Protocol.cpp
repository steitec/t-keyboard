#include "Protocol.h"
#include "Legacy.h"

namespace kb {

void Protocol::onReceive(const uint8_t* data, size_t len) {
    size_t i = 0;
    while (i < len) {
        const uint8_t cmd = data[i++];
        switch (cmd) {
            case kCmdBrightness:
            case kCmdAltBBrightness:
                if (i >= len) return;  // argument missing
                if (cmd == kCmdBrightness) backlight_.setDuty(data[i]);
                else backlight_.setAltBDuty(data[i]);
                ++i;
                break;
            case kCmdModeRaw: setMode(Mode::Raw); break;
            case kCmdModeKey: setMode(Mode::Key); break;
            case kCmdModeEvent: setMode(Mode::Event); break;
            case kCmdSleep: backlight_.sleep(); break;
            case kCmdWake: backlight_.wake(); break;
            case kCmdVersion: versionPending_ = true; break;
            default: break;
        }
    }
}

size_t Protocol::onRequest(uint8_t* out) {
    if (versionPending_) {
        versionPending_ = false;
        out[0] = kVersionMagic;
        out[1] = kProtocolVersion;
        return 2;
    }
    if (mode_ == Mode::Raw) {
        for (int c = 0; c < kCols; ++c) out[c] = last_[c];
        return kCols;
    }
    uint8_t v = 0;
    queue_.pop(v);
    if (queue_.empty()) overflowMarked_ = false;
    out[0] = v;
    return 1;
}

void Protocol::onScan(const MatrixState stable) {
    if (mode_ == Mode::Event) {
        for (int pass = 0; pass < 2; ++pass) {  // releases first, then presses
            const bool releases = pass == 0;
            for (int c = 0; c < kCols; ++c) {
                for (int r = 0; r < kRows; ++r) {
                    const bool was = (last_[c] >> r) & 1u;
                    const bool is = (stable[c] >> r) & 1u;
                    if (was == is || is == releases) continue;
                    const uint8_t ev = static_cast<uint8_t>(keyIndex(c, r) + 1);
                    pushEvent(releases ? static_cast<uint8_t>(ev | kEventRelease) : ev);
                }
            }
        }
    } else {
        const LegacyResult res = translateLegacy(last_, stable);
        if (res.toggleBacklight) backlight_.toggleAltB();
        if (mode_ == Mode::Key) {
            for (int i = 0; i < res.count; ++i) queue_.push(res.chars[i]);  // full: dropped
        }
    }
    for (int c = 0; c < kCols; ++c) last_[c] = stable[c];
}

void Protocol::setMode(Mode m) {
    mode_ = m;
    queue_.clear();
    overflowMarked_ = false;
    versionPending_ = false;  // a stale version reply must not answer the 0x04 handshake
    if (m != Mode::Event) return;
    for (int c = 0; c < kCols; ++c) {
        for (int r = 0; r < kRows; ++r) {
            if ((last_[c] >> r) & 1u) pushEvent(static_cast<uint8_t>(keyIndex(c, r) + 1));
        }
    }
}

void Protocol::pushEvent(uint8_t ev) {
    if (queue_.size() + 1 < Queue::capacity()) {
        queue_.push(ev);
    } else if (!overflowMarked_) {
        queue_.push(kOverflowMarker);
        overflowMarked_ = true;
    }
}

}  // namespace kb
