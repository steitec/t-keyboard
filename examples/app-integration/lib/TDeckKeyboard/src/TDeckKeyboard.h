// Driver for the LilyGO T-Deck keyboard (I2C 0x55).
//
// With the T-Keyboard firmware it uses event mode (press and release of every key) and
// sleep/wake for the backlight. With LilyGO's original firmware it falls back to reading
// single characters and to switching the backlight with the brightness command.
// The app code is the same for both.
#pragma once
#include <Arduino.h>
#include <Wire.h>

class TDeckKeyboard {
public:
    static constexpr uint8_t kAddress = 0x55;
    static constexpr uint8_t kNoKey = 0xFF;

    struct Event {
        uint8_t key;   // key number 0..34 (see the Protocol page), kNoKey with the original firmware
        bool pressed;  // true = pressed, false = released (original firmware: always true)
        char ch;       // character for this press (0 = none, e.g. Shift itself or a release)
    };

    // wire must already be started (on the T-Deck: Wire.begin(18, 8)).
    // Returns false if no keyboard answers.
    bool begin(TwoWire& wire = Wire);

    // true: T-Keyboard firmware (events, sleep/wake); false: original firmware.
    bool hasNewFirmware() const { return newFirmware_; }

    // Call every 5-15 ms. Returns true and fills ev if something happened.
    bool poll(Event& ev);

    // true while the key is held (only with the new firmware).
    bool isHeld(uint8_t key) const { return key < 35 && (held_ >> key) & 1ull; }

    void setBrightness(uint8_t duty);  // 0..255, works with both firmwares
    void sleep();                      // backlight off together with the screen
    void wake();                       // backlight back to the previous brightness

private:
    void send(uint8_t cmd);
    void send(uint8_t cmd, uint8_t arg);
    char charFor(uint8_t key) const;

    TwoWire* wire_ = nullptr;
    bool newFirmware_ = false;
    bool asleep_ = false;
    uint8_t brightness_ = 0;
    uint64_t held_ = 0;  // bit n = key n held
};
