#include "Debouncer.h"

namespace kb {

bool Debouncer::update(const MatrixState raw, uint32_t nowMs) {
    bool changed = false;
    for (int c = 0; c < kCols; ++c) {
        for (int r = 0; r < kRows; ++r) {
            const uint8_t bit = static_cast<uint8_t>(1u << r);
            const bool differs = ((raw[c] ^ stable_[c]) & bit) != 0;
            if (!differs) {
                pending_[c] &= static_cast<uint8_t>(~bit);
                continue;
            }
            if (!(pending_[c] & bit)) {
                pending_[c] |= bit;
                since_[c][r] = nowMs;
            } else if (nowMs - since_[c][r] >= stableMs_) {
                stable_[c] ^= bit;
                pending_[c] &= static_cast<uint8_t>(~bit);
                changed = true;
            }
        }
    }
    return changed;
}

}  // namespace kb
