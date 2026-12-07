#include "MatrixScanner.h"
#include <Arduino.h>

namespace hw {
namespace {
const uint8_t kRowPins[kb::kRows] = {0, 3, 19, 12, 18, 6, 7};
const uint8_t kColPins[kb::kCols] = {1, 4, 5, 11, 13};
constexpr uint32_t kSettleUs = 20;  // column driven low -> rows readable
}  // namespace

void MatrixScanner::begin() {
    for (uint8_t pin : kRowPins) pinMode(pin, INPUT_PULLUP);
    for (uint8_t pin : kColPins) pinMode(pin, INPUT);
}

void MatrixScanner::scan(kb::MatrixState out) {
    for (int c = 0; c < kb::kCols; ++c) {
        pinMode(kColPins[c], OUTPUT);
        digitalWrite(kColPins[c], LOW);
        delayMicroseconds(kSettleUs);
        uint8_t bits = 0;
        for (int r = 0; r < kb::kRows; ++r) {
            if (digitalRead(kRowPins[r]) == LOW) bits |= static_cast<uint8_t>(1u << r);
        }
        out[c] = bits;
        pinMode(kColPins[c], INPUT);
    }
}

}  // namespace hw
