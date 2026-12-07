// Character generation of the original firmware (docs/reference/Keyboard_ESP32C3_original.ino,
// printMatrix() and loop()), quirks included.
#include "Legacy.h"

namespace kb {
namespace {

// [col][row], 0 = not printable
const uint8_t kBase[kCols][kRows] = {
    {'q', 'w', 0, 'a', 0, ' ', 0},      // SYM, ALT, Mic
    {'e', 's', 'd', 'p', 'x', 'z', 0},  // Left Shift
    {'r', 'g', 't', 0, 'v', 'c', 'f'},  // Right Shift
    {'u', 'h', 'y', 0, 'b', 'n', 'j'},  // Enter
    {'o', 'l', 'i', 0, '$', 'm', 'k'},  // Backspace
};

const uint8_t kSymbol[kCols][kRows] = {
    {'#', '1', 0, '*', 0, 0, '0'},
    {'2', '4', '5', '@', '8', '7', 0},
    {'3', '/', '(', 0, '?', '9', '6'},
    {'_', ':', ')', 0, '!', ',', ';'},
    {'+', '"', '-', 0, 0, '.', '\''},
};

constexpr int kSymCol = 0, kSymRow = 2;
constexpr int kAltCol = 0, kAltRow = 4;
constexpr int kLShiftCol = 1, kLShiftRow = 6;
constexpr int kRShiftCol = 2, kRShiftRow = 3;
constexpr int kEnterCol = 3, kEnterRow = 3;
constexpr int kBackspCol = 4, kBackspRow = 3;
constexpr int kBCol = 3, kBRow = 4;
constexpr int kCCol = 2, kCRow = 5;

bool active(const MatrixState s, int col, int row) { return (s[col] >> row) & 1u; }
bool pressed(const MatrixState prev, const MatrixState now, int col, int row) {
    return active(now, col, row) && !active(prev, col, row);
}

}  // namespace

LegacyResult translateLegacy(const MatrixState prev, const MatrixState now) {
    LegacyResult r{};
    int8_t fromKeyC = -1;  // position in chars of the char produced by key C
    auto add = [&r](uint8_t c) {
        if (c != 0) r.chars[r.count++] = c;
    };

    const bool sym = active(now, kSymCol, kSymRow);
    const bool shift = active(now, kLShiftCol, kLShiftRow) || active(now, kRShiftCol, kRShiftRow);
    for (int row = 0; row < kRows; ++row) {
        for (int col = 0; col < kCols; ++col) {
            if (!pressed(prev, now, col, row)) continue;
            if (kBase[col][row] == 0 && kSymbol[col][row] == 0) continue;
            uint8_t c = sym ? kSymbol[col][row] : kBase[col][row];
            if (shift) c = static_cast<uint8_t>(c - 32);
            if (col == kCCol && row == kCRow && c != 0) fromKeyC = static_cast<int8_t>(r.count);
            add(c);
        }
    }
    if (pressed(prev, now, kEnterCol, kEnterRow)) add(0x0D);
    if (pressed(prev, now, kBackspCol, kBackspRow)) add(0x08);

    const bool alt = active(now, kAltCol, kAltRow);
    if (alt && pressed(prev, now, kBCol, kBRow)) {
        r.toggleBacklight = true;
        r.count = 0;
        fromKeyC = -1;
    }
    if (alt && pressed(prev, now, kCCol, kCRow)) {
        if (fromKeyC >= 0) {
            for (int i = fromKeyC; i + 1 < r.count; ++i) r.chars[i] = r.chars[i + 1];
            --r.count;
        }
        add(0x0C);
    }
    return r;
}

}  // namespace kb
