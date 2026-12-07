# T-Deck keyboard firmware (ESP32-C3) – implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A backward-compatible replacement firmware for the T-Deck's keyboard ESP32-C3 with
sleep/wake commands for the backlight, an event mode (press/release) and a version query.

**Architecture:** All logic (debouncing, original character generation, backlight state,
commands/responses, queue) lives hardware-independent in `src/core/` and is tested on the PC
with Unity. `src/hw/` and `src/main.cpp` are a thin Arduino layer: scan the matrix, set the
PWM, hand the I2C callbacks to the core. An S3 test program checks the protocol on the real
device.

**Tech stack:** PlatformIO, `espressif32@6.9.0` (Arduino core 2.0.17, `ledcSetup` API),
board `esp32-c3-devkitm-1`, C++17, Unity (`platform = native`).

**Spec:** `docs/superpowers/specs/2026-12-07-tdeck-keyboard-firmware-design.md`
Reference: `docs/reference/Keyboard_ESP32C3_original.ino` (MIT, upstream commit `12f12f8`)

## Global constraints

- I2C slave address `0x55`, SDA GPIO2, SCL GPIO10. Rows `{0, 3, 19, 12, 18, 6, 7}`,
  columns `{1, 4, 5, 11, 13}`, backlight GPIO9 (LEDC channel 0, 1000 Hz, 8 bit).
- Commands `0x01`–`0x04` behave as in the original (except the fixed `0x01` fallthrough).
  New: `0x05` sleep, `0x06` wake, `0x07` event mode, `0x08` version (reply `0xC3 0x01`).
- Response lengths: standard mode 1 byte, raw 5 bytes, event 1 byte, version 2 bytes.
- Event byte: `index + 1` (index = `col * 7 + row`, 0–34), bit 7 set = released.
  Overflow marker `0x7F`. `0x00` = nothing.
- Start: light off (duty 0), ALT+B default brightness 127, standard mode, awake.
- Every mode switch (`0x03`, `0x04`, `0x07`) clears the queue.
- CPU 80 MHz as in the original. `ARDUINO_USB_CDC_ON_BOOT=0` (GPIO18/19 are key rows).
- No logging in the I2C callbacks.
- **No AI assistant names and no co-author lines in files or commits.** Commits only in the
  user's name. Everything in English.
- `pio` lives in `~/.platformio/penv/bin/pio` (not on the PATH).

## Review focus

1. **Only the S3 restarts, the keyboard keeps power, an unread character is pending:**
   Meshtastic writes `0x04` and must read `0x00`. Test in task 5
   (`test_reset_via_0x04_hides_stale_char`).
2. **A key is already held when switching to event mode:** the app first gets a press
   event, later the release. Test in task 5 (`test_event_mode_reports_held_keys_on_entry`).
3. **The app does not collect events for a long time (e.g. because it hangs):** queue
   full, exactly one `0x7F` marker, normal operation once drained. Test in task 5
   (`test_event_overflow_single_marker_then_recovers`).
4. **Command without argument or several commands in one write** (`0x01` alone,
   `0x05 0x06`, unknown bytes): no crash, no misinterpretation. Tests in task 5
   (`test_brightness_without_argument_ignored`, `test_multiple_commands_in_one_write`,
   `test_unknown_command_ignored`).
5. **Bounce on release and short glitches:** a press shorter than the debounce time
   produces nothing; a bouncing contact produces exactly one press and one release. Tests
   in task 2 (`test_short_glitch_ignored`, `test_bouncing_press_single_edge`).

---

## File structure

```
platformio.ini                 environments: c3 (hardware), native (tests)
src/core/Matrix.h              constants kCols/kRows/kKeyCount, keyIndex(), MatrixState
src/core/RingQueue.h           fixed-size ring buffer (template, header-only)
src/core/Debouncer.h/.cpp      per-key debouncing
src/core/Legacy.h/.cpp         original key tables and character generation
src/core/Backlight.h/.cpp      backlight state incl. sleep
src/core/Protocol.h/.cpp       commands, modes, responses, queue
src/hw/MatrixScanner.h/.cpp    GPIO scanning
src/hw/I2cLink.h/.cpp          Wire slave, lock around the protocol core
src/main.cpp                   setup()/loop()
test/test_<module>/            Unity tests, one folder per module (each folder is one program)
tools/s3-tester/               separate PlatformIO project for the T-Deck (S3)
docs/PROTOCOL.md               protocol description for app developers
README.md                      build, test, flash, backup
```

---

### Task 1: Project skeleton, matrix constants, ring buffer

**Files:**
- Create: `platformio.ini`, `src/core/Matrix.h`, `src/core/RingQueue.h`,
  `test/test_ring_queue/test_main.cpp`, `README.md` (short: build/test)

**Interfaces:**
- Produces:
  - `namespace kb { constexpr int kCols = 5; constexpr int kRows = 7; constexpr int kKeyCount = 35; constexpr int keyIndex(int col, int row) { return col * kRows + row; } using MatrixState = uint8_t[kCols]; }`
    (MatrixState: bit `r` of byte `c` = key (c, r) pressed, same as the raw format)
  - `template <size_t N> class kb::RingQueue { bool push(uint8_t); bool pop(uint8_t& out); void clear(); size_t size() const; bool empty() const; static constexpr size_t capacity(); }`

- [ ] **Step 1: Create `platformio.ini`**

```ini
[platformio]
default_envs = c3

[env:c3]
platform = espressif32@6.9.0
board = esp32-c3-devkitm-1
framework = arduino
board_build.flash_mode = dio
monitor_speed = 115200
upload_speed = 460800
test_ignore = *
build_unflags = -std=gnu++11
build_flags = -std=gnu++17 -D ARDUINO_USB_MODE=1 -D ARDUINO_USB_CDC_ON_BOOT=0 -D KB_DEBUG=1 -I src/core

[env:native]
platform = native
test_framework = unity
build_flags = -std=gnu++17 -I src/core
build_src_filter = -<*> +<core/>
test_build_src = yes
```

- [ ] **Step 2: Write failing tests for RingQueue**

Tests: `test_fifo_order` (push 1,2,3 → pop 1,2,3), `test_full_rejects_push`
(`RingQueue<4>`: 4× push true, 5th false, size 4), `test_pop_empty_returns_false`,
`test_clear_empties`, `test_wraparound` (alternating push/pop 10× past capacity 4, order kept).

- [ ] **Step 3: Run tests** – `~/.platformio/penv/bin/pio test -e native` → FAIL (header missing)
- [ ] **Step 4: Implement `Matrix.h` and `RingQueue.h`**
- [ ] **Step 5: Tests green** – `~/.platformio/penv/bin/pio test -e native` → PASS
- [ ] **Step 6: Commit**

---

### Task 2: Debouncing

**Files:** Create `src/core/Debouncer.h`, `src/core/Debouncer.cpp`, `test/test_debouncer/test_main.cpp`

**Interfaces:**
- Consumes: `kb::MatrixState`, `kb::kCols`, `kb::kRows`
- Produces: `class kb::Debouncer { explicit Debouncer(uint32_t stableMs = 5); bool update(const MatrixState raw, uint32_t nowMs); const uint8_t* stable() const; }`
  `update` returns `true` if `stable()` changed.

Rule per key: if `raw` differs from the stable state, a candidate starts with a timestamp;
if the candidate stays unchanged for `stableMs` (`now - since >= stableMs`), it becomes
stable. If `raw` returns to the stable value, the candidate is dropped.

- [ ] **Step 1: Failing tests**
  - `test_initially_all_released`: `stable()[c] == 0` for all c.
  - `test_press_accepted_after_stable_time`: raw (2,5) pressed at t=0..4 → not stable; at t=5 → `update` true, `stable()[2] == 1<<5`.
  - `test_short_glitch_ignored`: pressed t=0..2, released from t=3 until t=20 → `stable()[2] == 0`, `update` never true.
  - `test_bouncing_press_single_edge`: sequence t=0:1, 1:0, 2:1, 3:0, 4:1, then 1 until t=20 → exactly one `update` true, pressed afterwards.
  - `test_release_debounced`: like pressing, the other way round.
  - `test_independent_keys`: two keys in different columns with offset times become stable independently.
  - `test_millis_wraparound`: start at `0xFFFFFFFE`, press stable after 5 ms (unsigned difference).
- [ ] **Step 2: Check FAIL**
- [ ] **Step 3: Implement**
- [ ] **Step 4: Check PASS**
- [ ] **Step 5: Commit**

---

### Task 3: Original character generation (standard mode)

**Files:** Create `src/core/Legacy.h`, `src/core/Legacy.cpp`, `test/test_legacy/test_main.cpp`

**Interfaces:**
- Consumes: `kb::MatrixState`, `kb::keyIndex`
- Produces:
  ```cpp
  namespace kb {
  struct LegacyResult { uint8_t chars[kKeyCount + 3]; uint8_t count; bool toggleBacklight; };
  LegacyResult translateLegacy(const MatrixState prev, const MatrixState now);
  }
  ```
  `prev`/`now` are debounced states; press edge = set in `now`, not in `prev`.

Tables `keyboard[col][row]` and `keyboard_symbol[col][row]` 1:1 from
`docs/reference/Keyboard_ESP32C3_original.ino` (lines 126–204), `NULL` → 0.

Rules (from the original's `printMatrix()` and `loop()`):
1. Press edges in order **row outer, column inner**. A key is "printable" if `keyboard`
   **or** `keyboard_symbol` ≠ 0.
2. Character = `keyboard_symbol` if SYM (0,2) is held, else `keyboard`. If LSHIFT (1,6) or
   RSHIFT (2,3) is held: `(uint8_t)(char - 32)` (also for 0 → `0xE0`).
3. Then, in this order: press edge ENTER (3,3) → `0x0D`; BACKSPACE (4,3) → `0x08`.
4. ALT (0,4) held + press edge B (3,4): `toggleBacklight = true`, drop all characters of
   this scan (`count = 0`).
5. ALT held + press edge C (2,5): remove the character produced by key (2,5), append `0x0C`.
6. Characters with value `0x00` are not emitted (in the original indistinguishable from "nothing").

- [ ] **Step 1: Failing tests** (helper `press(state, col, row)`)
  - `test_plain_letters`: q (0,0) → `'q'`; k (4,6) → `'k'`; space (0,5) → `' '`.
  - `test_shift_uppercase`: LSHIFT held + a (0,3) → `'A'`; RSHIFT + a → `'A'`.
  - `test_shift_space_gives_nothing`: Shift + space → `count == 0` (' ' − 32 = 0).
  - `test_symbol_layer`: SYM + w (0,1) → `'1'`; SYM + mic (0,6) → `'0'`.
  - `test_shift_on_symbol_quirk`: Shift + SYM + w → `'1' - 32` = `0x11`.
  - `test_symbol_null_entry`: SYM + a (0,3) → `'*'`; SYM + space (0,5) (symbol NULL) → `count == 0`; SYM + Shift + space → `{0xE0}`.
  - `test_mic_without_sym_gives_nothing`: mic (0,6) alone → `count == 0`.
  - `test_enter_backspace`: ENTER → `0x0D`; BACKSPACE → `0x08`; Shift + ENTER → `0x0D`.
  - `test_alt_b_toggles_without_char`: ALT held, press edge B → `toggleBacklight`, `count == 0`.
  - `test_alt_c_gives_0x0c`: ALT held, press edge C → exactly `{0x0C}`.
  - `test_alt_other_letter_passes`: ALT + x → `'x'`.
  - `test_only_edges`: key pressed in prev and now → no characters.
  - `test_order_row_major`: simultaneous edges p (1,3) and q (0,0) → `{'q','p'}` (row 0 before row 3).
  - `test_modifiers_alone_silent`: SYM, ALT, Shift alone → `count == 0`.
- [ ] **Step 2: Check FAIL**
- [ ] **Step 3: Implement**
- [ ] **Step 4: Check PASS**
- [ ] **Step 5: Commit**

---

### Task 4: Backlight state with sleep

**Files:** Create `src/core/Backlight.h`, `src/core/Backlight.cpp`, `test/test_backlight/test_main.cpp`

**Interfaces:**
- Produces:
  ```cpp
  class kb::Backlight {
   public:
    void setDuty(uint8_t duty);      // 0x01
    void setAltBDuty(uint8_t duty);  // 0x02, only > 30
    void toggleAltB();               // ALT+B
    void sleep();                    // 0x05
    void wake();                     // 0x06
    uint8_t output() const;          // current PWM value
    bool asleep() const;
  };
  ```

State as in the original: `duty_ = 0`, `altBDuty_ = 127`, `on_ = false`, `output_ = 0`;
plus `asleep_`, `restore_`.

- [ ] **Step 1: Failing tests**
  - `test_boot_state`: `output() == 0`, `!asleep()`.
  - `test_set_duty`: `setDuty(200)` → 200; `setDuty(0)` → 0.
  - `test_alt_b_from_boot_uses_default`: `toggleAltB()` → 127; again → 0.
  - `test_alt_b_uses_user_duty`: `setDuty(80)`, `toggleAltB()` → 0, `toggleAltB()` → 80.
  - `test_alt_b_duty_threshold`: `setAltBDuty(30)` ignored; `setAltBDuty(31)` → toggle from boot = 31.
  - `test_sleep_wake_restores`: `setDuty(150)`, `sleep()` → 0, `asleep()`; `wake()` → 150.
  - `test_double_sleep_keeps_restore`: `setDuty(150)`, `sleep()`, `sleep()`, `wake()` → 150.
  - `test_wake_without_sleep_noop`: `setDuty(90)`, `wake()` → 90.
  - `test_set_duty_while_asleep`: `setDuty(150)`, `sleep()`, `setDuty(60)` → output 0; `wake()` → 60.
  - `test_alt_b_while_asleep_noop`: `setDuty(150)`, `sleep()`, `toggleAltB()` → 0; `wake()` → 150.
    (Changed after the final review: ALT+B now ends sleep and lights up – see the spec.)
  - `test_sleep_when_off_stays_off`: boot, `sleep()`, `wake()` → 0.
  - `test_alt_b_after_wake`: `setDuty(150)`, `sleep()`, `wake()`, `toggleAltB()` → 0.
- [ ] **Step 2: Check FAIL**
- [ ] **Step 3: Implement**
- [ ] **Step 4: Check PASS**
- [ ] **Step 5: Commit**

---

### Task 5: Protocol core (commands, modes, responses)

**Files:** Create `src/core/Protocol.h`, `src/core/Protocol.cpp`, `test/test_protocol/test_main.cpp`

**Interfaces:**
- Consumes: `RingQueue<32>`, `translateLegacy`, `Backlight`, `MatrixState`, `keyIndex`
- Produces:
  ```cpp
  namespace kb {
  enum class Mode : uint8_t { Key, Raw, Event };
  constexpr uint8_t kVersionMagic = 0xC3, kProtocolVersion = 0x01, kOverflowMarker = 0x7F;
  constexpr size_t kMaxResponse = 5;
  class Protocol {
   public:
    void onReceive(const uint8_t* data, size_t len);   // I2C write
    size_t onRequest(uint8_t* out);                   // fills out (capacity kMaxResponse), returns length
    void onScan(const MatrixState stable);            // after every change of the debounced state
    Mode mode() const;
    const Backlight& backlight() const;
  };
  }
  ```

Behaviour:
- `onReceive`: bytes in order as commands. `0x01 d` → `setDuty`; `0x02 d` → `setAltBDuty`
  (if `d` is missing: ignore the command, stop). `0x03`/`0x04`/`0x07` → set mode + clear the
  queue; `0x07` also queues press events for all keys held in `stable` (ascending index).
  `0x05`/`0x06` → `sleep`/`wake`. `0x08` → mark a version reply as pending. Skip unknown bytes.
- `onRequest`: version reply pending → `0xC3 0x01` (2 bytes), clear the mark, queue
  untouched. Otherwise Key: 1 byte (pop or 0); Raw: 5 bytes = last `stable`;
  Event: 1 byte (pop or 0).
- `onScan`: compares with the previously passed state.
  Key: `translateLegacy` → queue the characters (full: drop), `toggleBacklight` → `toggleAltB()`.
  Raw: only ALT+B (via `translateLegacy(...).toggleBacklight`), no characters.
  Event: first all release events, then all press events, each by ascending index.
  Queueing when `size() >= 31`: if there was no marker since the queue was last empty →
  queue `0x7F`; drop the event. A marker is possible again once the queue has been empty.

- [ ] **Step 1: Failing tests** (helpers: `send({...})`, `read()` → vector)
  - `test_boot_read_is_zero`: boot, `read()` == `{0x00}`.
  - `test_meshtastic_probe`: `send({0x04})`, `read()` == `{0x00}`.
  - `test_reset_via_0x04_hides_stale_char`: produce key q (onScan), `send({0x04})`, `read()` == `{0x00}`.
  - `test_chars_queued_not_lost`: two scans with q then w without reading → `read()` `'q'`, then `'w'`, then `0`.
  - `test_raw_mode_five_bytes`: `send({0x03})`, scan with (2,5) and (0,0) → `{0x01, 0, 0x20, 0, 0}`.
  - `test_raw_mode_no_chars_after_return`: `0x03`, key q, `0x04` → `read()` `{0x00}`.
  - `test_alt_b_in_raw_mode_toggles`: `0x03`, ALT+B → `backlight().output() == 127`.
  - `test_brightness_cmd_no_fallthrough`: `send({0x01, 100, 0x05})` → light 0, `asleep()`; then `send({0x06})` → 100.
  - `test_brightness_without_argument_ignored`: `send({0x01})` → `output() == 0`.
  - `test_alt_b_duty_cmd`: `send({0x02, 50})`, ALT+B → 50.
  - `test_multiple_commands_in_one_write`: `send({0x01, 90, 0x05, 0x06})` → 90, `!asleep()`.
  - `test_unknown_command_ignored`: `send({0x42, 0x04})` → mode Key, no crash.
  - `test_version_response`: `send({0x08})`, `read()` == `{0xC3, 0x01}`, then `{0x00}`.
  - `test_version_keeps_pending_char`: key q, `send({0x08})`, `read()` `{0xC3,0x01}`, `read()` `{'q'}`.
  - `test_event_press_release`: `send({0x07})`, scan a (0,3) pressed → `read()` `{0x04}`; released → `{0x84}`.
  - `test_event_simultaneous`: scan with q (0,0) and k (4,6) → `{0x01}` and `{0x23}`.
  - `test_event_mode_reports_held_keys_on_entry`: scan with SHIFT (1,6) held in key mode, `send({0x07})` → `read()` `{0x0E}`.
  - `test_event_mode_no_alt_shortcuts`: event mode, ALT+B → light unchanged, events for ALT and B arrive.
  - `test_event_overflow_single_marker_then_recovers`: 40 press/release scans without reading → 31 events + `0x7F`, no second `0x7F`; read everything until `0x00`; new key press → normal event.
  - `test_sleep_keeps_reporting_keys`: `send({0x01,100,0x05})`, key q → `read()` `{'q'}`, light stays 0.
  - `test_mode_switch_clears_queue`: event mode, key, `send({0x07})` again with no key held → `read()` `{0x00}`.
- [ ] **Step 2: Check FAIL**
- [ ] **Step 3: Implement**
- [ ] **Step 4: Check PASS** – all tests green
- [ ] **Step 5: Commit**

---

### Task 6: Hardware layer and firmware build

**Files:** Create `src/hw/MatrixScanner.h/.cpp`, `src/hw/I2cLink.h/.cpp`, `src/main.cpp`

**Interfaces:**
- Consumes: `kb::Protocol`, `kb::Debouncer`, `kb::MatrixState`
- Produces:
  - `class hw::MatrixScanner { void begin(); void scan(kb::MatrixState out); }`
  - `class hw::I2cLink { void begin(kb::Protocol& p); template<class F> void withLock(F f); }`
    (`portMUX_TYPE` + `portENTER_CRITICAL`/`portEXIT_CRITICAL` around every access to
    `Protocol`, in the callbacks and in `loop()`)

Requirements:
- `MatrixScanner::scan`: all rows permanently `INPUT_PULLUP`, columns `INPUT`; per column
  `OUTPUT`/`LOW`, short wait (`delayMicroseconds`, start value 20 µs, builder adjusts), read
  all rows, column back to `INPUT`. Target: a full scan ≤ 5 ms (rather < 1 ms).
- `I2cLink::begin`: register `Wire.onReceive`/`Wire.onRequest`, then
  `Wire.begin((uint8_t)0x55, 2, 10, 100000UL)`. `onReceive(int len)`: up to 16 bytes via
  `Wire.read()` into a buffer, then `protocol.onReceive` under the lock. `onRequest()`:
  `protocol.onRequest(buf)` under the lock, then `Wire.write(buf, n)` outside the lock.
- `main.cpp`: `setCpuFrequencyMhz(80)`; `ledcSetup(0, 1000, 8)`, `ledcAttachPin(9, 0)`,
  `ledcWrite(0, 0)`; start scanner and I2C. `loop()`: scan every 1 ms,
  `debouncer.update(raw, millis())`; on change `protocol.onScan(debouncer.stable())` under
  the lock; then read `backlight().output()` and call `ledcWrite` only on change.
  With `KB_DEBUG`: print mode and brightness changes on `Serial` (115200) from `loop()`,
  never from the callbacks.

- [ ] **Step 1: Implement**
- [ ] **Step 2: Check build** – `~/.platformio/penv/bin/pio run -e c3` → `SUCCESS`
- [ ] **Step 3: Tests still green** – `pio test -e native`
- [ ] **Step 4: Commit**

---

### Task 7: S3 test program and documentation

**Files:** Create `tools/s3-tester/platformio.ini`, `tools/s3-tester/src/main.cpp`,
`docs/PROTOCOL.md`; modify `README.md`

**Interfaces:**
- Consumes: protocol from task 5 (only via I2C)

S3 tester (separate PlatformIO project, `espressif32@6.9.0`, board `esp32-s3-devkitc-1`,
`-D ARDUINO_USB_CDC_ON_BOOT=1`): GPIO10 HIGH (keyboard power), wait 500 ms,
`Wire.begin(18, 8)`. Each sequence at 100 kHz and 400 kHz, output `PASS`/`FAIL` per check
over USB serial:
1. Write `0x04`, read with STOP (1 byte) → `0x00`.
2. Write `0x04` with `endTransmission(false)` (repeated start), read → `0x00`.
3. Write `0x08`, read 2 bytes → `0xC3 0x01`.
4. `0x01 0x80` → "light on?" (visual check, 2 s); `0x05` → dark; `0x06` → on again.
5. `0x07` → show events for 20 s (`P<idx>`/`R<idx>`, `OVF`).
6. `0x04` → show characters for 20 s.
Note in the README: the tester replaces the app on the S3; install it like the other apps
(e.g. as a T-Boot slot) – the builder checks this against t-SSH/t-Boot.

`docs/PROTOCOL.md`: command table, response lengths, event encoding with key table
(index → key), version detection with fallback, example code (Arduino) for `kbSleep()`,
`kbWake()`, `kbReadEvent()`, `kbHasNewFirmware()`.

`README.md`: build, tests, CP2102 wiring (TXD→GPIO20, RXD→GPIO21, GND; only 3V3, never
+5V), boot mode by hand (hold GPIO9 to GND, tap EN to GND), backup
(`esptool.py --chip esp32c3 --port /dev/ttyUSB0 read_flash 0 ALL original-backup.bin`),
flashing (`pio run -e c3 -t upload`), way back with the backup (`write_flash 0 original-backup.bin`).

- [ ] **Step 1: Write the S3 tester**
- [ ] **Step 2: Check build** – `cd tools/s3-tester && ~/.platformio/penv/bin/pio run` → `SUCCESS`
- [ ] **Step 3: Write `docs/PROTOCOL.md` and `README.md`**
- [ ] **Step 4: Check for assistant mentions** – search (without `.pio`/`.git`) for the AI assistant's name and for co-author lines → no hits
- [ ] **Step 5: Commit**

---

### Task 8: Bring-up on the device (once the cable has arrived, together with the user)

Manual, step by step with the user:

- [ ] **Step 1:** Find GPIO20/21, GPIO9, EN, GND on the keyboard board (schematic / visual check).
- [ ] **Step 2:** Boot mode, `esptool.py --chip esp32c3 flash_id` → note the flash size
  (adjust `board_upload.flash_size` if needed).
- [ ] **Step 3:** Backup `read_flash 0 ALL original-backup.bin` (not into the repo).
- [ ] **Step 4:** Flash the new firmware, watch the serial log (start, mode changes).
- [ ] **Step 5:** Run the S3 tester: all `PASS` at 100 and 400 kHz; visual check of the light.
- [ ] **Step 6:** Start Meshtastic: keyboard detected, typing, ALT+B, ALT+C.
- [ ] **Step 7:** Test t-SSH and t-64 unchanged (characters arrive as before).
- [ ] **Step 8:** Feed deviations back as bugs into tasks 5/6, record the result in the README, commit + push.
