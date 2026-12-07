# T-Keyboard – I2C protocol

The keyboard is an I2C slave at address **0x55** (on the T-Deck: SDA GPIO18, SCL GPIO8 of the
ESP32-S3; set `BOARD_POWERON` GPIO10 HIGH first). There is no interrupt line: the master polls
regularly (e.g. every 5–15 ms).

## Commands (write)

| Command | Argument | Effect | Since |
|---|---|---|---|
| `0x01` | brightness 0–255 | set the backlight (0 = off) | original |
| `0x02` | brightness 31–255 | brightness ALT+B uses when `0x01` set 0 | original |
| `0x03` | – | raw mode | original |
| `0x04` | – | standard mode (characters) | original |
| `0x05` | – | sleep: remember brightness, light off | new (v1) |
| `0x06` | – | wake: restore the remembered brightness | new (v1) |
| `0x07` | – | event mode (press/release) | new (v1) |
| `0x08` | – | version query: the next read returns `0xC3 0x01` (a mode switch discards the reply) | new (v1) |

**Always send a STOP condition between write and read** (Arduino: `Wire.endTransmission()` or
`endTransmission(true)`, not `false`). With a repeated start, the I2C slave of the Arduino-ESP32
core 2.0.17 answers the read before it has processed the written command. Meshtastic and the
original examples send a STOP.

Several commands may be sent in one write (e.g. `0x01 0x80 0x05`). Unknown bytes are ignored.
Every mode switch (`0x03`, `0x04`, `0x07`) clears the queue.

### Sleep and wake

- `0x01` while asleep only stores the value for waking; the light stays off.
- ALT+B (standard and raw mode) ends the sleep and switches the light on. So the key stays
  usable when the app that sent `0x05` is no longer running.
- Keys are still reported while asleep. The app decides whether a key press wakes it.
- A second `0x05`, or `0x06` without a previous `0x05`, has no effect.

## Reading

| Mode | Bytes per read | Content |
|---|---|---|
| standard (at start) | 1 | next character, `0x00` = none |
| raw | 5 | one byte per column, bit r = row r pressed (debounced) |
| event | 1 | next event, `0x00` = none |
| after `0x08` | 2 | `0xC3 0x01` (once, then as in the mode) |

Characters in standard mode are the same as with LilyGO's original firmware: letters, Shift =
upper case (−32), SYM = symbol layer, ENTER `0x0D`, BACKSPACE `0x08`, ALT+C `0x0C`, ALT+B
toggles the backlight. Unlike the original, no characters are lost when typing fast (queue
with 32 entries).

### Events

```
bit 7     : 1 = released, 0 = pressed
bits 0..6 : key number + 1 (1..35)
0x7F      : overflow – events were lost; fetch the state again in raw mode if needed
```

When event mode is switched on, every key already held first gets a press event. ALT+B and
ALT+C have no effect in event mode; all keys, including Shift, SYM and ALT, are ordinary keys.

### Key numbers

| No. | Key | No. | Key | No. | Key | No. | Key | No. | Key |
|---|---|---|---|---|---|---|---|---|---|
| 0 | Q | 7 | E | 14 | R | 21 | U | 28 | O |
| 1 | W | 8 | S | 15 | G | 22 | H | 29 | L |
| 2 | SYM | 9 | D | 16 | T | 23 | Y | 30 | I |
| 3 | A | 10 | P | 17 | right Shift | 24 | Enter | 31 | Backspace |
| 4 | ALT | 11 | X | 18 | V | 25 | B | 32 | $ |
| 5 | Space | 12 | Z | 19 | C | 26 | N | 33 | M |
| 6 | Microphone | 13 | left Shift | 20 | F | 27 | J | 34 | K |

## Example (Arduino, master)

```cpp
#include <Wire.h>
constexpr uint8_t KB = 0x55;

static void kbSend(uint8_t cmd) {
    Wire.beginTransmission(KB);
    Wire.write(cmd);
    Wire.endTransmission();
}

// true if the new firmware is running; otherwise keep reading characters as before
bool kbHasNewFirmware() {
    kbSend(0x08);
    uint8_t b[2] = {};
    if (Wire.requestFrom(KB, (uint8_t)2) != 2) return false;
    b[0] = Wire.read();
    b[1] = Wire.read();
    return b[0] == 0xC3 && b[1] >= 0x01;
}

void kbSleep() { kbSend(0x05); }   // switch off together with the screen
void kbWake()  { kbSend(0x06); }   // switch on together with the screen

// Event mode: call kbSend(0x07) once, then call this regularly.
// Returns 0 = nothing, otherwise the event byte (see above).
uint8_t kbReadEvent() {
    if (Wire.requestFrom(KB, (uint8_t)1) != 1) return 0;
    return Wire.read();
}
```

With the original firmware the version query returns a character or `0x00`, never `0xC3`.
So an app can safely check and otherwise stay with reading single characters.
