#pragma once
#include <stdint.h>
#include "Matrix.h"

namespace kb {

// Per-key debouncing: a key changes state only after the raw value has been
// different from the stable value, and unchanged, for stableMs.
class Debouncer {
public:
    explicit Debouncer(uint32_t stableMs = 5) : stableMs_(stableMs) {}

    // Feed one raw scan. Returns true if stable() changed.
    bool update(const MatrixState raw, uint32_t nowMs);
    const uint8_t* stable() const { return stable_; }

private:
    uint32_t stableMs_;
    uint8_t stable_[kCols] = {};
    uint8_t pending_[kCols] = {};  // bit set: key has a candidate (raw != stable)
    uint32_t since_[kCols][kRows] = {};
};

}  // namespace kb
