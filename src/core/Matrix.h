#pragma once
#include <stdint.h>

namespace kb {

constexpr int kCols = 5;
constexpr int kRows = 7;
constexpr int kKeyCount = kCols * kRows;

// Linear key number 0..34, used for event bytes.
constexpr int keyIndex(int col, int row) { return col * kRows + row; }

// Bit r of byte c = key (c, r) pressed. Same layout as the raw-mode response.
using MatrixState = uint8_t[kCols];

}  // namespace kb
