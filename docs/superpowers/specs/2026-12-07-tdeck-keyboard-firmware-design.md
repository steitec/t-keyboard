# T-Deck keyboard firmware (ESP32-C3) – design

Date: 2026-12-07

## Purpose and background

The keyboard of the LilyGO T-Deck is driven by its own ESP32-C3, which sits as an
I2C slave (address 0x55) on the bus of the ESP32-S3. LilyGO's original firmware
(`examples/Keyboard_ESP32C3/Keyboard_ESP32C3.ino` in the Xinyuan-LilyGO/T-Deck repo)
returns only one character per read and knows neither hold/release nor a sleep state
for the backlight.

The goal is a new firmware that

1. is **fully backward compatible**: Meshtastic and every other program that uses the
   original firmware keeps working unchanged;
2. offers **new commands** that let our own apps (t-64, t-SSH) put the keyboard
   backlight to sleep and wake it together with the screen;
3. offers an **event mode** in which apps learn about every press and release of each
   key, also with several keys held at once.

Main benefit: t-64 (C64 emulator) currently fakes held keys by keeping them pressed for a
fixed number of polls. With real press/release events, games, modifier combinations and
auto-fire work properly. t-SSH benefits from modifier combinations. Syncing screen and
keyboard light is programmed later by the user in his apps; this firmware only has to
provide the commands.

## Goals

- Bit-exact behaviour of the original firmware for all existing commands and for reading
  characters in standard mode.
- New commands: sleep, wake, event mode, version query.
- No lost key presses, even when typing fast (queue instead of a single variable).
- Proper debouncing.
- Logic testable on the PC without hardware (the programming cable is still on its way).

## Non-goals

- No automatic detection of whether the screen is off. The C3 cannot see the screen;
  the app tells it by command.
- The keyboard does **not** switch its light on by itself when a key is pressed while
  asleep. Waking always comes from the app (user's decision: keyboard and screen should
  stay in sync).
- No changes to Meshtastic, t-64 or t-SSH in this project.
- No new keyboard layout, no change to the characters delivered in standard mode.

## Anti-goals (a failure even if it "works")

- Meshtastic no longer detects the keyboard, or mistakes it for the BQ27220 battery
  gauge (see compatibility below).
- A program using the original protocol gets different characters than before.
- The keyboard blocks or stretches the I2C bus (clock stretching) so that the touch
  controller or other devices on the bus are disturbed.

## Constraints

### Hardware (taken from the original firmware)

| Function | GPIO |
|---|---|
| I2C SDA / SCL | 2 / 10 (slave, address 0x55, original: 100 kHz) |
| Rows (input, pull-up) | 0, 3, 19, 12, 18, 6, 7 (7 rows) |
| Columns (driven LOW one at a time) | 1, 4, 5, 11, 13 (5 columns) |
| Backlight (PWM) | 9 (LEDC, 1 kHz, 8 bit) |

No interrupt line to the S3: the master has to poll. The keyboard is powered via
`BOARD_POWERON` (GPIO10 of the S3), so it can lose power during the S3's deep sleep and
restart afterwards.

Note: the S3 master (t-SSH) runs the bus at 400 kHz, the original firmware initialises
the slave with 100 kHz. For an ESP32 slave the frequency parameter does not matter; the
firmware must work at both clock rates.

### Key layout (original, `keyboard[col][row]`)

```
col 0: q  w  SYM a  ALT ' '  MIC
col 1: e  s  d   p  x   z    LSHIFT
col 2: r  g  t   RSHIFT v c  f
col 3: u  h  y   ENTER  b n  j
col 4: o  l  i   BACKSP $ m  k
```

Symbol layer (while SYM (0,2) is held):

```
col 0: #  1  –  *  –  –  0
col 1: 2  4  5  @  8  7  –
col 2: 3  /  (  –  ?  9  6
col 3: _  :  )  –  !  ,  ;
col 4: +  "  -  –  –  .  '
```

### Behaviour of the original firmware that must be kept

- **Reading in standard mode:** 1 byte, the next character or `0x00` if there is none.
- **Character generation:** Shift (LSHIFT (1,6) or RSHIFT (2,3) held) subtracts 32 from
  the character, also on the symbol layer (original quirk, kept). ENTER → `0x0D`,
  BACKSP → `0x08`, ALT+C → `0x0C`. ALT+B toggles the backlight and produces no
  character. Characters are produced on the press edge only.
- **Commands (write):**
  - `0x01 <duty>`: set brightness (0–255). `duty > 0` means light on, `0` means off.
  - `0x02 <duty>`: set the default brightness for ALT+B, only if `duty > 30`.
  - `0x03`: raw mode. A read returns 5 bytes, one per column, bit r = row r pressed.
  - `0x04`: standard mode (characters).
- **Start:** light off (duty 0), ALT+B default brightness 127, standard mode.
- **ALT+B:** if the light is on, it is switched off. Otherwise the brightness last set
  with `0x01` is used or, if that is 0, the ALT+B default brightness.

### Reference for "bit-exact"

The reference is the upstream file `examples/Keyboard_ESP32C3/Keyboard_ESP32C3.ino` at
commit `12f12f8` (2025-06-20), stored as `docs/reference/Keyboard_ESP32C3_original.ino`.
If the tables in this document and that file disagree, the file wins. Edge cases such as
SYM + a key with a `NULL` entry, Shift+Space, or whether ALT/MIC alone produce
characters are derived from the code and pinned by tests. After backing up the device
firmware we check that the device really runs this version (designer's call).

### Compatibility with Meshtastic (checked in its source code)

- During its bus scan Meshtastic writes the byte `0x04` to 0x55 and reads 1 byte. **Only
  if the result is 0** is the device treated as the T-Deck keyboard, otherwise as the
  BQ27220 battery gauge. So after `0x04` the new firmware must return `0x00` on the first
  read as long as no key was pressed. At start-up this is always the case.
- After that Meshtastic polls single bytes (`requestFrom(0x55, 1)`) and sends **no**
  brightness commands.

### Known bugs of the original firmware that get fixed

- `0x01` falls through into the `0x02` branch without `break` and consumes another byte.
  Fixed. Existing masters send only 2 bytes and are not affected.
- No debouncing: added.
- Several characters in one scan: only the last one survives. Replaced by a queue. For
  old masters the only change is that no characters are lost any more.

## Chosen approach: extend the existing command set (option A)

### Options considered

| Option | Summary | Assessment |
|---|---|---|
| **A: extend the command set** | `0x01`–`0x04` unchanged, new commands from `0x05` | **Chosen.** Collides with nothing existing masters do. Simple polling. |
| B: register model (like the BBQ10 keyboard) | write a register first, then read | Cleaner, but the register numbers overlap the old commands (Meshtastic writes `0x04`). Tricky and error-prone. |
| C: use raw mode `0x03` only | the app detects edges itself | Least firmware work, but short presses between two polls are lost and every app has to rebuild the logic. Sleep commands would still be needed. |

The user chose **A**, with **PlatformIO** (Arduino framework), like his other projects.

### New commands

| Command | Meaning |
|---|---|
| `0x05` | **Sleep:** remember the current brightness, light off. |
| `0x06` | **Wake:** restore the remembered brightness. |
| `0x07` | Switch on **event mode** (back with `0x04` or `0x03`). |
| `0x08` | **Version query:** the next read returns 2 bytes: magic `0xC3`, protocol version `0x01`. |

#### Sleep / wake – details (designer's calls)

- The sleep state is its own flag, independent of the mode.
- `0x05` while asleep: no effect (does not remember "0" as brightness).
- `0x06` without a previous sleep: no effect.
- `0x01 <duty>` while asleep: the value is stored as the value to restore, the light
  stays off. This lets an app change the brightness without breaking the sleep.
- ALT+B while asleep: ends the sleep and switches the light on (changed after the review:
  otherwise ALT+B would be dead if the S3 restarts after `0x05` into a program such as
  Meshtastic, which never sends `0x06`).
- Keys are scanned and reported normally while asleep, so the app can use a key press as
  a reason to wake.
- If the light was off (duty 0) before `0x05`, it stays off after `0x06`.

#### Event mode – details

- Every read returns exactly 1 byte: the oldest event in the queue, or `0x00` if there is
  none. There is no block read, because the Arduino I2C slave does not know how many
  bytes the master requests: events prepared in advance but not read would be lost
  (correction after reviewing the original firmware).
- **Encoding of an event byte:** bits 0–5 = key number + 1 (1–35), bit 7 = 1 on release,
  0 on press, bit 6 = 0. Key number = `col * 7 + row`. So `0x00` never means "key".
- **Overflow:** when the queue overflows, new events are lost and the special byte
  `0x7F` is queued once. The app then knows it should fetch the state again, e.g. in raw
  mode.
- In event mode there is **no** character translation and **no** firmware shortcut
  (ALT+B, ALT+C). The app has full control; modifiers are ordinary keys with their own
  events.
- Switching to event mode clears the queue and fills it with press events for keys
  already held (see "Mode switches and queues").

#### Version query – details

- After `0x08` the **next** read returns `0xC3 0x01`. After that, things continue in the
  previous mode. A waiting character or event is not consumed.
- Detection in the app: write `0x08`, read 2 bytes. If the first byte is `0xC3`, the new
  firmware is present. The original firmware ignores `0x08` and returns a character or
  `0x00`. Remaining risk: with the original firmware a waiting character could happen to
  be `0xC3`. That cannot happen: the original firmware produces only values < 0x80 and,
  as the only value above, `0xE0` (Shift on a `NULL` entry of the symbol layer, an
  original quirk).

### Mode switches and queues (designer's calls)

- Every mode switch (`0x03`, `0x04`, `0x07`) clears the character and event queue,
  **including `0x04` when standard mode is already active**. So the first read after
  `0x04` reliably returns `0x00`, even if only the S3 restarts and the keyboard keeps its
  power. This matters for Meshtastic's detection.
- Characters are produced only in standard mode, events only in event mode.
- ALT+B works in standard and raw mode (as in the original), not in event mode.
- **Fixed response length per mode:** standard mode 1 byte, raw mode 5 bytes, event mode
  1 byte, version reply 2 bytes (as in the original, the firmware provides exactly these
  bytes; what a master reads beyond them is undefined). t-64, t-SSH and Meshtastic read
  only 1 byte in standard mode.
- **When event mode is switched on**, the queues are cleared and a press event is queued
  for every key held at that moment. So the app knows the initial state, and a later
  release is never "orphaned".

### Scanning and debouncing

- Scanning as in the original (column LOW, read rows), but with shorter waits so that a
  full scan takes far less than the original's ~35 ms (target: ≤ 5 ms).
- Debouncing per key: a change of state counts only once it has been stable over several
  consecutive scans (window about 5–10 ms, exact value left to the builder).
- Characters in standard mode, events in event mode and the raw image are all based on
  the **debounced** state.

### I2C slave responses

The ESP32 slave has to have the answer ready before the master reads (Arduino core:
`onRequest` or a pre-filled transmit buffer). The firmware must make sure that the answer
expected after command `0x04` or `0x08` is correct on the immediately following read.
With a repeated start, the slave of core 2.0.17 answers the read before processing the
command; masters therefore have to send a STOP (documented in `docs/PROTOCOL.md`, checked
on the device with the S3 tester). This is critical for Meshtastic's detection and must be
verified on the hardware.

## Structure and tests

- PlatformIO project, board ESP32-C3, Arduino framework.
- The logic (debouncing, character generation, queues, command handling, backlight state)
  lives in hardware-independent modules. Hardware access (GPIO, LEDC, Wire) sits behind a
  thin layer.
- PlatformIO environment `native` with Unity tests for all the logic, running without
  hardware. Important test cases:
  - Original character output for all keys with and without Shift/SYM, ALT+B, ALT+C.
  - Meshtastic sequence: start → `0x04` → read returns `0x00`.
  - `0x01` bug fixed, `0x02` with threshold 30.
  - Sleep/wake including the special cases above.
  - Event encoding, several keys at once, overflow.
  - The version query does not consume a waiting character.
- A second environment for the C3 (hardware build).
- A short protocol description for app developers (`docs/PROTOCOL.md`) and an example for
  the master side (S3) for testing on the device.
- Before the first flash: back up the original firmware with `esptool.py read_flash`, so
  there is a way back.

## Flashing and debugging

- GPIO18/19 (the C3's USB) are keyboard rows, so **no USB-CDC and no USB-JTAG**. In the
  build: `ARDUINO_USB_CDC_ON_BOOT=0`, log output on UART0.
- The user's tool: USB-TTL adapter with CP2102, with 3V3, TXD, RXD, GND and +5V broken
  out. **No DTR/RTS**, so no automatic reset into the bootloader:
  - Adapter TXD → C3 GPIO20 (RX), adapter RXD → C3 GPIO21 (TX), GND → GND.
  - Boot mode by hand: hold GPIO9 to GND, tap EN to GND (reset), release GPIO9. GPIO9 is
    also the backlight pin; the firmware must not disturb it during boot, which is no
    problem in operation.
  - Power from the T-Deck itself or via **3V3**, never +5V to the 3.3 V pin.
  - Where GPIO20/21, GPIO9 and EN can be reached on the keyboard board is for the builder
    to find out on the device or from the schematic.
- Logs: debug output on UART0 at 115200 baud, can be switched off at compile time. The
  I2C callbacks do not log directly (timing), but through a buffer.
- Hardware check of the critical points (answer to `0x04`/`0x08` on the immediately
  following read, with and without repeated start, at 100 and 400 kHz) with an S3 test
  sketch (Arduino, `Wire`, as in t-SSH) plus the C3's serial output.
- First step on the device: backup with
  `esptool.py --chip esp32c3 read_flash 0 ALL original.bin`.

## Left to the builder

- Exact debounce time and scan rate.
- Queue size (suggestion: 32 entries).
- Project layout and module names.
- How exactly the I2C response buffers are prepared with the Arduino-ESP32 core.

## Designer's calls (not explicitly decided by the user)

- Command numbers `0x05`–`0x08` and version magic `0xC3 0x01`.
- Encoding of event bytes and overflow marker `0x7F`.
- Behaviour of `0x01`, ALT+B, repeated `0x05`/`0x06` while asleep.
- No firmware shortcuts in event mode.
- The original quirk "Shift subtracts 32, also for symbols" is kept.
- A queue in standard mode as well.
