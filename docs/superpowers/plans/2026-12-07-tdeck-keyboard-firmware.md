# T-Deck Tastatur-Firmware (ESP32-C3) – Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Eine abwärtskompatible Ersatz-Firmware für den Tastatur-ESP32-C3 des T-Deck mit
Schlaf-/Weckbefehlen für die Beleuchtung, Ereignismodus (Drücken/Loslassen) und
Versionsabfrage.

**Architecture:** Die gesamte Logik (Entprellung, Original-Zeichenbildung,
Beleuchtungszustand, Befehle/Antworten, Warteschlange) liegt hardwareunabhängig in
`src/core/` und wird auf dem PC mit Unity getestet. `src/hw/` und `src/main.cpp` sind
eine dünne Arduino-Schicht: Matrix abtasten, PWM setzen, I2C-Callbacks an den Kern
weiterreichen. Ein S3-Testprogramm prüft das Protokoll auf dem echten Gerät.

**Tech Stack:** PlatformIO, `espressif32@6.9.0` (Arduino-Core 2.0.17, `ledcSetup`-API),
Board `esp32-c3-devkitm-1`, C++17, Unity (`platform = native`).

**Spec:** `docs/superpowers/specs/2026-12-07-tdeck-keyboard-firmware-design.md`
Referenz: `docs/reference/Keyboard_ESP32C3_original.ino` (MIT, Upstream-Commit `12f12f8`)

## Global Constraints

- I2C-Slave-Adresse `0x55`, SDA GPIO2, SCL GPIO10. Zeilen `{0, 3, 19, 12, 18, 6, 7}`,
  Spalten `{1, 4, 5, 11, 13}`, Beleuchtung GPIO9 (LEDC-Kanal 0, 1000 Hz, 8 Bit).
- Befehle `0x01`–`0x04` verhalten sich wie im Original (außer behobenem `0x01`-Fallthrough).
  Neu: `0x05` Schlafen, `0x06` Aufwachen, `0x07` Ereignismodus, `0x08` Version
  (Antwort `0xC3 0x01`).
- Antwortlängen: Standardmodus 1 Byte, Raw 5 Bytes, Ereignis 1 Byte, Version 2 Bytes.
- Ereignisbyte: `index + 1` (index = `col * 7 + row`, 0–34), Bit 7 gesetzt = losgelassen.
  Überlaufmarke `0x7F`. `0x00` = nichts da.
- Start: Licht aus (Duty 0), ALT+B-Standardhelligkeit 127, Standardmodus, wach.
- Jeder Moduswechsel (`0x03`, `0x04`, `0x07`) leert die Warteschlange.
- CPU 80 MHz wie im Original. `ARDUINO_USB_CDC_ON_BOOT=0` (GPIO18/19 sind Tastenzeilen).
- Kein Logging in den I2C-Callbacks.
- **Keine KI-Assistenten-Namen und keine Mitautor-Vermerke in Dateien oder Commits.** Commits nur
  auf den Namen des Nutzers.
- `pio` liegt unter `~/.platformio/penv/bin/pio` (nicht im PATH).

## Review Focus

1. **Nur der S3 startet neu, die Tastatur behält Strom, ein ungelesenes Zeichen liegt
   noch an:** Meshtastic schreibt `0x04` und muss `0x00` lesen. Test in Task 5
   (`test_reset_via_0x04_hides_stale_char`).
2. **Eine Taste ist beim Umschalten in den Ereignismodus schon gedrückt:** Die App bekommt
   zuerst ein Drück-Ereignis, später das Loslassen. Test in Task 5
   (`test_event_mode_reports_held_keys_on_entry`).
3. **Die App holt lange keine Ereignisse ab (z. B. weil sie hängt):** Warteschlange voll,
   genau eine `0x7F`-Marke, danach geht es normal weiter, sobald geleert wurde. Test in
   Task 5 (`test_event_overflow_single_marker_then_recovers`).
4. **Befehl ohne Argument oder mehrere Befehle in einer Übertragung** (`0x01` allein,
   `0x05 0x06`, unbekannte Bytes): kein Absturz, keine Fehlinterpretation. Tests in
   Task 5 (`test_brightness_without_argument_ignored`, `test_multiple_commands_in_one_write`,
   `test_unknown_command_ignored`).
5. **Prellen beim Loslassen und kurze Tipp-Impulse:** Ein Tastendruck kürzer als die
   Entprellzeit erzeugt nichts; ein prellender Kontakt erzeugt genau ein Drücken und ein
   Loslassen. Tests in Task 2 (`test_short_glitch_ignored`, `test_bouncing_press_single_edge`).

---

## Dateistruktur

```
platformio.ini                 Umgebungen: c3 (Hardware), native (Tests)
src/core/Matrix.h              Konstanten kCols/kRows/kKeyCount, keyIndex(), MatrixState
src/core/RingQueue.h           Ringpuffer fester Größe (Template, header-only)
src/core/Debouncer.h/.cpp      Entprellung je Taste
src/core/Legacy.h/.cpp         Original-Tastentabellen und Zeichenbildung
src/core/Backlight.h/.cpp      Beleuchtungszustand inkl. Schlaf
src/core/Protocol.h/.cpp       Befehle, Modi, Antworten, Warteschlange
src/hw/MatrixScanner.h/.cpp    GPIO-Abtastung
src/hw/I2cLink.h/.cpp          Wire-Slave, Sperre um den Protocol-Kern
src/main.cpp                   setup()/loop()
test/test_core/*.cpp           Unity-Tests (eine Datei je Modul)
tools/s3-tester/               eigenes PlatformIO-Projekt für den T-Deck (S3)
docs/PROTOCOL.md               Protokollbeschreibung für App-Entwickler
README.md                      Bauen, Testen, Flashen, Sichern
```

---

### Task 1: Projektgerüst, Matrix-Konstanten, Ringpuffer

**Files:**
- Create: `platformio.ini`, `src/core/Matrix.h`, `src/core/RingQueue.h`,
  `test/test_core/test_ring_queue.cpp`, `README.md` (Kurzfassung: Bauen/Testen)
- Modify: `.gitignore` (bleibt wie ist, prüfen dass `.pio/` drin ist)

**Interfaces:**
- Produces:
  - `namespace kb { constexpr int kCols = 5; constexpr int kRows = 7; constexpr int kKeyCount = 35; constexpr int keyIndex(int col, int row) { return col * kRows + row; } using MatrixState = uint8_t[kCols]; }`
    (MatrixState: Bit `r` von Byte `c` = Taste (c, r) gedrückt, identisch zum Raw-Format)
  - `template <size_t N> class kb::RingQueue { bool push(uint8_t); bool pop(uint8_t& out); void clear(); size_t size() const; bool empty() const; static constexpr size_t capacity(); }`

- [ ] **Step 1: `platformio.ini` anlegen**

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

- [ ] **Step 2: Failing Tests für RingQueue schreiben** (`test/test_core/test_ring_queue.cpp`)

Tests: `test_fifo_order` (push 1,2,3 → pop 1,2,3), `test_full_rejects_push`
(`RingQueue<4>`: 4× push true, 5. false, size 4), `test_pop_empty_returns_false`,
`test_clear_empties`, `test_wraparound` (abwechselnd push/pop 10× über Kapazität 4, Reihenfolge stimmt).

- [ ] **Step 3: Test laufen lassen** – `~/.platformio/penv/bin/pio test -e native` → FAIL (Header fehlt)
- [ ] **Step 4: `Matrix.h` und `RingQueue.h` implementieren**
- [ ] **Step 5: Tests grün** – `~/.platformio/penv/bin/pio test -e native` → PASS
- [ ] **Step 6: Commit** – `git add -A && git commit -m "Projektgeruest, Matrix-Konstanten, RingQueue"`

---

### Task 2: Entprellung

**Files:** Create `src/core/Debouncer.h`, `src/core/Debouncer.cpp`, `test/test_core/test_debouncer.cpp`

**Interfaces:**
- Consumes: `kb::MatrixState`, `kb::kCols`, `kb::kRows`
- Produces: `class kb::Debouncer { explicit Debouncer(uint32_t stableMs = 5); bool update(const MatrixState raw, uint32_t nowMs); const uint8_t* stable() const; }`
  `update` gibt `true` zurück, wenn sich `stable()` geändert hat.

Regel je Taste: Weicht `raw` vom stabilen Zustand ab, startet ein Kandidat mit Zeitstempel;
bleibt der Kandidat `stableMs` lang unverändert (`now - since >= stableMs`), wird er stabil.
Kehrt `raw` zum stabilen Wert zurück, verfällt der Kandidat.

- [ ] **Step 1: Failing Tests**
  - `test_initially_all_released`: `stable()[c] == 0` für alle c.
  - `test_press_accepted_after_stable_time`: raw (2,5) gedrückt bei t=0..4 → nicht stabil; bei t=5 → `update` true, `stable()[2] == 1<<5`.
  - `test_short_glitch_ignored`: gedrückt t=0..2, losgelassen ab t=3, weiter bis t=20 → `stable()[2] == 0`, `update` nie true.
  - `test_bouncing_press_single_edge`: Folge t=0:1, 1:0, 2:1, 3:0, 4:1, dann 1 bis t=20 → genau ein `update`-true, danach gedrückt.
  - `test_release_debounced`: wie Drücken, nur umgekehrt.
  - `test_independent_keys`: zwei Tasten in verschiedenen Spalten mit versetzten Zeiten werden unabhängig stabil.
  - `test_millis_wraparound`: Start bei `0xFFFFFFFE`, Drücken stabil nach 5 ms (unsigned Differenz).
- [ ] **Step 2: FAIL prüfen** – `pio test -e native -f test_core`
- [ ] **Step 3: Implementieren**
- [ ] **Step 4: PASS prüfen**
- [ ] **Step 5: Commit** – `"Entprellung je Taste"`

---

### Task 3: Original-Zeichenbildung (Standardmodus)

**Files:** Create `src/core/Legacy.h`, `src/core/Legacy.cpp`, `test/test_core/test_legacy.cpp`

**Interfaces:**
- Consumes: `kb::MatrixState`, `kb::keyIndex`
- Produces:
  ```cpp
  namespace kb {
  struct LegacyResult { uint8_t chars[kKeyCount + 3]; uint8_t count; bool toggleBacklight; };
  LegacyResult translateLegacy(const MatrixState prev, const MatrixState now);
  }
  ```
  `prev`/`now` sind entprellte Zustände; Druckflanke = in `now` gesetzt, in `prev` nicht.

Tabellen `keyboard[col][row]` und `keyboard_symbol[col][row]` 1:1 aus
`docs/reference/Keyboard_ESP32C3_original.ino` (Zeilen 126–204), `NULL` → 0.

Regeln (aus `printMatrix()` und `loop()` des Originals):
1. Druckflanken in Reihenfolge **Zeile außen, Spalte innen**. Eine Taste ist „druckbar“, wenn
   `keyboard` **oder** `keyboard_symbol` ≠ 0.
2. Zeichen = `keyboard_symbol` wenn SYM (0,2) gehalten, sonst `keyboard`. Ist LSHIFT (1,6)
   oder RSHIFT (2,3) gehalten: `(uint8_t)(zeichen - 32)` (auch bei 0 → `0xE0`).
3. Danach in dieser Reihenfolge: Druckflanke ENTER (3,3) → `0x0D`; BACKSPACE (4,3) → `0x08`.
4. ALT (0,4) gehalten + Druckflanke B (3,4): `toggleBacklight = true`, alle Zeichen dieses
   Durchgangs verwerfen (`count = 0`).
5. ALT gehalten + Druckflanke C (2,5): das von Taste (2,5) erzeugte Zeichen entfernen, `0x0C` anhängen.
6. Zeichen mit Wert `0x00` werden nicht ausgegeben (im Original nicht von „nichts“ unterscheidbar).

- [ ] **Step 1: Failing Tests** (Hilfsfunktion `press(state, col, row)`)
  - `test_plain_letters`: q (0,0) → `'q'`; k (4,6) → `'k'`; Leertaste (0,5) → `' '`.
  - `test_shift_uppercase`: LSHIFT gehalten + a (0,3) → `'A'`; RSHIFT + a → `'A'`.
  - `test_shift_space_gives_nothing`: Shift + Leertaste → `count == 0` (' ' − 32 = 0).
  - `test_symbol_layer`: SYM + w (0,1) → `'1'`; SYM + Mic (0,6) → `'0'`.
  - `test_shift_on_symbol_quirk`: Shift + SYM + w → `'1' - 32` = `0x11`.
  - `test_symbol_null_entry`: SYM + a (0,3) → `'*'`; SYM + Leertaste (0,5) (Symbol NULL) → `count == 0`; SYM + Shift + Leertaste → `{0xE0}`.
  - `test_mic_without_sym_gives_nothing`: Mic (0,6) allein → `count == 0`.
  - `test_enter_backspace`: ENTER → `0x0D`; BACKSPACE → `0x08`; Shift + ENTER → `0x0D`.
  - `test_alt_b_toggles_without_char`: ALT gehalten, Druckflanke B → `toggleBacklight`, `count == 0`.
  - `test_alt_c_gives_0x0c`: ALT gehalten, Druckflanke C → genau `{0x0C}`.
  - `test_alt_other_letter_passes`: ALT + x → `'x'`.
  - `test_only_edges`: Taste in prev und now gedrückt → keine Zeichen.
  - `test_order_row_major`: gleichzeitige Flanken p (1,3) und q (0,0) → `{'q','p'}` (Zeile 0 vor Zeile 3).
  - `test_modifiers_alone_silent`: SYM, ALT, Shift allein → `count == 0`.
- [ ] **Step 2: FAIL prüfen**
- [ ] **Step 3: Implementieren**
- [ ] **Step 4: PASS prüfen**
- [ ] **Step 5: Commit** – `"Original-Zeichenbildung (Standardmodus)"`

Hinweis: Die erwarteten Werte in `test_symbol_null_entry` gegen die Tabelle im
Referenzcode prüfen; bei Abweichung gilt der Referenzcode.

---

### Task 4: Beleuchtungszustand mit Schlaf

**Files:** Create `src/core/Backlight.h`, `src/core/Backlight.cpp`, `test/test_core/test_backlight.cpp`

**Interfaces:**
- Produces:
  ```cpp
  class kb::Backlight {
   public:
    void setDuty(uint8_t duty);      // 0x01
    void setAltBDuty(uint8_t duty);  // 0x02, nur > 30
    void toggleAltB();               // ALT+B
    void sleep();                    // 0x05
    void wake();                     // 0x06
    uint8_t output() const;          // aktueller PWM-Wert
    bool asleep() const;
  };
  ```

Zustand wie Original: `duty_ = 0`, `altBDuty_ = 127`, `on_ = false`, `output_ = 0`;
dazu `asleep_`, `restore_`.

- [ ] **Step 1: Failing Tests**
  - `test_boot_state`: `output() == 0`, `!asleep()`.
  - `test_set_duty`: `setDuty(200)` → 200; `setDuty(0)` → 0.
  - `test_alt_b_from_boot_uses_default`: `toggleAltB()` → 127; nochmal → 0.
  - `test_alt_b_uses_user_duty`: `setDuty(80)`, `toggleAltB()` → 0, `toggleAltB()` → 80.
  - `test_alt_b_duty_threshold`: `setAltBDuty(30)` ignoriert; `setAltBDuty(31)` → Toggle aus Boot = 31.
  - `test_sleep_wake_restores`: `setDuty(150)`, `sleep()` → 0, `asleep()`; `wake()` → 150.
  - `test_double_sleep_keeps_restore`: `setDuty(150)`, `sleep()`, `sleep()`, `wake()` → 150.
  - `test_wake_without_sleep_noop`: `setDuty(90)`, `wake()` → 90.
  - `test_set_duty_while_asleep`: `setDuty(150)`, `sleep()`, `setDuty(60)` → output 0; `wake()` → 60.
  - `test_alt_b_while_asleep_noop`: `setDuty(150)`, `sleep()`, `toggleAltB()` → 0; `wake()` → 150.
  - `test_sleep_when_off_stays_off`: Boot, `sleep()`, `wake()` → 0.
  - `test_alt_b_after_wake`: `setDuty(150)`, `sleep()`, `wake()`, `toggleAltB()` → 0.
- [ ] **Step 2: FAIL prüfen**
- [ ] **Step 3: Implementieren**
- [ ] **Step 4: PASS prüfen**
- [ ] **Step 5: Commit** – `"Beleuchtungszustand mit Schlaf/Aufwachen"`

---

### Task 5: Protokoll-Kern (Befehle, Modi, Antworten)

**Files:** Create `src/core/Protocol.h`, `src/core/Protocol.cpp`, `test/test_core/test_protocol.cpp`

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
    void onReceive(const uint8_t* data, size_t len);   // I2C-Schreibzugriff
    size_t onRequest(uint8_t* out);                   // füllt out (Kapazität kMaxResponse), gibt Länge zurück
    void onScan(const MatrixState stable);            // nach jeder Änderung des entprellten Zustands
    Mode mode() const;
    const Backlight& backlight() const;
  };
  }
  ```

Verhalten:
- `onReceive`: Bytes der Reihe nach als Befehle. `0x01 d` → `setDuty`; `0x02 d` → `setAltBDuty`
  (fehlt `d`: Befehl ignorieren, Ende). `0x03`/`0x04`/`0x07` → Modus setzen + Warteschlange
  leeren; `0x07` reiht zusätzlich Drück-Ereignisse aller in `stable` gehaltenen Tasten ein
  (aufsteigender Index). `0x05`/`0x06` → `sleep`/`wake`. `0x08` → Versionsantwort vormerken.
  Unbekannte Bytes überspringen.
- `onRequest`: Versionsantwort vorgemerkt → `0xC3 0x01` (2 Bytes), Vormerkung löschen,
  Warteschlange unberührt. Sonst Key: 1 Byte (pop oder 0); Raw: 5 Bytes = letzter `stable`;
  Event: 1 Byte (pop oder 0).
- `onScan`: vergleicht mit dem zuletzt übergebenen Zustand.
  Key: `translateLegacy` → Zeichen einreihen (voll: verwerfen), `toggleBacklight` → `toggleAltB()`.
  Raw: nur ALT+B (über `translateLegacy(...).toggleBacklight`), keine Zeichen.
  Event: erst alle Loslass-Ereignisse, dann alle Drück-Ereignisse, je aufsteigender Index.
  Einreihen bei `size() >= 31`: falls noch keine Marke seit dem letzten Leerwerden →
  `0x7F` einreihen; Ereignis verwerfen. Die Marke ist wieder möglich, sobald die Warteschlange leer war.

- [ ] **Step 1: Failing Tests** (Hilfen: `send({...})`, `read()` → Vektor)
  - `test_boot_read_is_zero`: Boot, `read()` == `{0x00}`.
  - `test_meshtastic_probe`: `send({0x04})`, `read()` == `{0x00}`.
  - `test_reset_via_0x04_hides_stale_char`: Taste q erzeugen (onScan), `send({0x04})`, `read()` == `{0x00}`.
  - `test_chars_queued_not_lost`: zwei Scans mit q dann w ohne Lesen → `read()` `'q'`, dann `'w'`, dann `0`.
  - `test_raw_mode_five_bytes`: `send({0x03})`, Scan mit (2,5) und (0,0) → `{0x01, 0, 0x20, 0, 0}`.
  - `test_raw_mode_no_chars_after_return`: `0x03`, Taste q, `0x04` → `read()` `{0x00}`.
  - `test_alt_b_in_raw_mode_toggles`: `0x03`, ALT+B → `backlight().output() == 127`.
  - `test_brightness_cmd_no_fallthrough`: `send({0x01, 100, 0x05})` → Licht 0, `asleep()`; danach `send({0x06})` → 100.
  - `test_brightness_without_argument_ignored`: `send({0x01})` → `output() == 0`.
  - `test_alt_b_duty_cmd`: `send({0x02, 50})`, ALT+B → 50.
  - `test_multiple_commands_in_one_write`: `send({0x01, 90, 0x05, 0x06})` → 90, `!asleep()`.
  - `test_unknown_command_ignored`: `send({0x42, 0x04})` → Modus Key, kein Absturz.
  - `test_version_response`: `send({0x08})`, `read()` == `{0xC3, 0x01}`, danach `{0x00}`.
  - `test_version_keeps_pending_char`: Taste q, `send({0x08})`, `read()` `{0xC3,0x01}`, `read()` `{'q'}`.
  - `test_event_press_release`: `send({0x07})`, Scan a (0,3) gedrückt → `read()` `{0x04}`; losgelassen → `{0x84}`.
  - `test_event_simultaneous`: Scan mit q (0,0) und k (4,6) → `{0x01}` und `{0x23}`.
  - `test_event_mode_reports_held_keys_on_entry`: Scan mit SHIFT (1,6) gehalten im Key-Modus, `send({0x07})` → `read()` `{0x0E}`.
  - `test_event_mode_no_alt_shortcuts`: Event-Modus, ALT+B → Licht unverändert, Ereignisse für ALT und B kommen.
  - `test_event_overflow_single_marker_then_recovers`: 40 Drück/Loslass-Scans ohne Lesen → 31 Ereignisse + `0x7F`, kein zweites `0x7F`; alles lesen bis `0x00`; neuer Tastendruck → normales Ereignis.
  - `test_sleep_keeps_reporting_keys`: `send({0x01,100,0x05})`, Taste q → `read()` `{'q'}`, Licht bleibt 0.
  - `test_mode_switch_clears_queue`: Event-Modus, Taste, `send({0x07})` erneut ohne gehaltene Taste → `read()` `{0x00}`.
- [ ] **Step 2: FAIL prüfen**
- [ ] **Step 3: Implementieren**
- [ ] **Step 4: PASS prüfen** – alle Tests in `test_core` grün
- [ ] **Step 5: Commit** – `"Protokoll-Kern: Befehle, Modi, Ereignisse, Version"`

---

### Task 6: Hardware-Schicht und Firmware-Build

**Files:** Create `src/hw/MatrixScanner.h/.cpp`, `src/hw/I2cLink.h/.cpp`, `src/main.cpp`

**Interfaces:**
- Consumes: `kb::Protocol`, `kb::Debouncer`, `kb::MatrixState`
- Produces:
  - `class hw::MatrixScanner { void begin(); void scan(kb::MatrixState out); }`
  - `class hw::I2cLink { void begin(kb::Protocol& p); template<class F> void withLock(F f); }`
    (`portMUX_TYPE` + `portENTER_CRITICAL`/`portEXIT_CRITICAL` um jeden Zugriff auf `Protocol`,
    in Callbacks und in `loop()`)

Vorgaben:
- `MatrixScanner::scan`: alle Zeilen dauerhaft `INPUT_PULLUP`, Spalten `INPUT`; je Spalte
  `OUTPUT`/`LOW`, kurz warten (`delayMicroseconds`, Startwert 20 µs, Builder passt an), alle
  Zeilen lesen, Spalte zurück auf `INPUT`. Ziel: ganzer Durchgang ≤ 5 ms (eher < 1 ms).
- `I2cLink::begin`: `Wire.onReceive`/`Wire.onRequest` registrieren, dann
  `Wire.begin((uint8_t)0x55, 2, 10, 100000UL)`. `onReceive(int len)`: bis zu 16 Bytes per
  `Wire.read()` in Puffer, dann `protocol.onReceive` unter Sperre. `onRequest()`:
  `protocol.onRequest(buf)` unter Sperre, dann `Wire.write(buf, n)` außerhalb der Sperre.
- `main.cpp`: `setCpuFrequencyMhz(80)`; `ledcSetup(0, 1000, 8)`, `ledcAttachPin(9, 0)`,
  `ledcWrite(0, 0)`; Scanner und I2C starten. `loop()`: alle 1 ms scannen,
  `debouncer.update(raw, millis())`; bei Änderung `protocol.onScan(debouncer.stable())` unter
  Sperre; danach `backlight().output()` lesen und `ledcWrite` nur bei Änderung.
  Mit `KB_DEBUG`: Modus- und Helligkeitswechsel aus `loop()` heraus auf `Serial` (115200)
  ausgeben, nie aus den Callbacks.

- [ ] **Step 1: Implementieren**
- [ ] **Step 2: Build prüfen** – `~/.platformio/penv/bin/pio run -e c3` → `SUCCESS`
- [ ] **Step 3: Tests weiterhin grün** – `pio test -e native`
- [ ] **Step 4: Commit** – `"Hardware-Schicht und C3-Build"`

---

### Task 7: S3-Testprogramm und Dokumentation

**Files:** Create `tools/s3-tester/platformio.ini`, `tools/s3-tester/src/main.cpp`,
`docs/PROTOCOL.md`; Modify `README.md`

**Interfaces:**
- Consumes: Protokoll aus Task 5 (nur über I2C)

S3-Tester (eigenes PlatformIO-Projekt, `espressif32@6.9.0`, Board `esp32-s3-devkitc-1`,
`-D ARDUINO_USB_CDC_ON_BOOT=1`): GPIO10 HIGH (Strom Tastatur), 500 ms warten,
`Wire.begin(18, 8)`. Ablauf jeweils bei 100 kHz und 400 kHz, Ausgabe `PASS`/`FAIL` je Punkt
über USB-Seriell:
1. `0x04` schreiben, mit Stop lesen (1 Byte) → `0x00`.
2. `0x04` schreiben mit `endTransmission(false)` (Repeated Start), lesen → `0x00`.
3. `0x08` schreiben, 2 Bytes lesen → `0xC3 0x01`.
4. `0x01 0x80` → „Licht an?“ (Sichtprüfung, 2 s); `0x05` → dunkel; `0x06` → wieder an.
5. `0x07` → 20 s lang Ereignisse anzeigen (`P<idx>`/`R<idx>`, `OVF`).
6. `0x04` → 20 s lang Zeichen anzeigen.
Hinweis im README: Der Tester ersetzt die App auf dem S3; Installation wie bei den
anderen Apps (z. B. als T-Boot-Slot) – der Builder prüft das an t-SSH/t-Boot.

`docs/PROTOCOL.md`: Befehlstabelle, Antwortlängen, Ereigniskodierung mit Tastentabelle
(Index → Taste), Versionserkennung mit Fallback, Beispielcode (Arduino) für
`kbSleep()`, `kbWake()`, `kbReadEvent()`, `kbHasNewFirmware()`.

`README.md`: Bauen, Tests, Verkabelung CP2102 (TXD→GPIO20, RXD→GPIO21, GND; nur 3V3, nie
+5V), Bootmodus von Hand (GPIO9 an GND halten, EN kurz an GND), Sicherung
(`esptool.py --chip esp32c3 --port /dev/ttyUSB0 read_flash 0 ALL original-backup.bin`),
Flashen (`pio run -e c3 -t upload`), Rückweg mit der Sicherung (`write_flash 0 original-backup.bin`).

- [ ] **Step 1: S3-Tester schreiben**
- [ ] **Step 2: Build prüfen** – `cd tools/s3-tester && ~/.platformio/penv/bin/pio run` → `SUCCESS`
- [ ] **Step 3: `docs/PROTOCOL.md` und `README.md` schreiben**
- [ ] **Step 4: Auf Assistenten-Erwähnungen prüfen** – Suche (ohne `.pio`/`.git`) nach dem Namen des KI-Assistenten und nach Mitautor-Vermerken → keine Treffer
- [ ] **Step 5: Commit und Push** – `git commit -m "S3-Tester, Protokoll- und Flash-Doku"`, `git push nas main && git push origin main`

---

### Task 8: Inbetriebnahme am Gerät (wenn das Kabel da ist, mit dem Nutzer)

Manuell, Schritt für Schritt mit dem Nutzer:

- [ ] **Step 1:** Pins GPIO20/21, GPIO9, EN, GND auf der Tastaturplatine finden (Schaltplan/Sichtprüfung).
- [ ] **Step 2:** Bootmodus, `esptool.py --chip esp32c3 flash_id` → Flash-Größe notieren
  (ggf. `board_upload.flash_size` anpassen).
- [ ] **Step 3:** Sicherung `read_flash 0 ALL original-backup.bin` (nicht ins Repo).
- [ ] **Step 4:** Neue Firmware flashen, seriellen Log mitlesen (Start, Moduswechsel).
- [ ] **Step 5:** S3-Tester laufen lassen: alle `PASS` bei 100 und 400 kHz; Sichtprüfung Licht.
- [ ] **Step 6:** Meshtastic starten: Tastatur wird erkannt, Tippen, ALT+B, ALT+C.
- [ ] **Step 7:** t-SSH und t-64 unverändert testen (Zeichen kommen wie vorher).
- [ ] **Step 8:** Abweichungen als Fehler zurück in Task 5/6, Ergebnis im README festhalten, Commit + Push.
