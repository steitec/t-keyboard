#pragma once
#include <stdint.h>
#include "Matrix.h"

namespace kb {

// Characters of one scan as the original LilyGO firmware produces them.
struct LegacyResult {
    uint8_t chars[kKeyCount + 3];
    uint8_t count;
    bool toggleBacklight;  // ALT+B was pressed
};

// prev/now: debounced states of two consecutive scans.
LegacyResult translateLegacy(const MatrixState prev, const MatrixState now);

}  // namespace kb
