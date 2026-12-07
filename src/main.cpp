// T-Keyboard: firmware for the ESP32-C3 keyboard controller of the LilyGO T-Deck.
#include <Arduino.h>
#include "Debouncer.h"
#include "Protocol.h"
#include "hw/I2cLink.h"
#include "hw/MatrixScanner.h"

namespace {
constexpr uint8_t kBacklightPin = 9;
constexpr uint8_t kBacklightChannel = 0;
constexpr uint32_t kBacklightFreq = 1000;
constexpr uint8_t kBacklightBits = 8;
constexpr uint32_t kScanIntervalMs = 1;

kb::Protocol protocol;
kb::Debouncer debouncer;
hw::MatrixScanner scanner;
hw::I2cLink i2c;

uint8_t shownDuty = 0;
uint32_t lastScanMs = 0;
#ifdef KB_DEBUG
kb::Mode loggedMode = kb::Mode::Key;
bool loggedAsleep = false;
#endif
}  // namespace

void setup() {
    setCpuFrequencyMhz(80);
#ifdef KB_DEBUG
    Serial.begin(115200);
    Serial.println("T-Keyboard start");
#endif
    ledcSetup(kBacklightChannel, kBacklightFreq, kBacklightBits);
    ledcAttachPin(kBacklightPin, kBacklightChannel);
    ledcWrite(kBacklightChannel, 0);
    scanner.begin();
    i2c.begin(protocol);
}

void loop() {
    const uint32_t now = millis();
    if (now - lastScanMs < kScanIntervalMs) {
        delay(1);  // let the idle task sleep the CPU instead of spinning
        return;
    }
    lastScanMs = now;

    kb::MatrixState raw;
    scanner.scan(raw);
    const bool changed = debouncer.update(raw, now);

    uint8_t duty = 0;
    kb::Mode mode = kb::Mode::Key;
    bool asleep = false;
    i2c.withLock([&](kb::Protocol& p) {
        if (changed) p.onScan(debouncer.stable());
        duty = p.backlight().output();
        mode = p.mode();
        asleep = p.backlight().asleep();
    });

    if (duty != shownDuty) {
        ledcWrite(kBacklightChannel, duty);
        shownDuty = duty;
#ifdef KB_DEBUG
        Serial.printf("backlight %u\n", duty);
#endif
    }
#ifdef KB_DEBUG
    if (mode != loggedMode || asleep != loggedAsleep) {
        Serial.printf("mode %u asleep %u\n", static_cast<unsigned>(mode), asleep ? 1u : 0u);
        loggedMode = mode;
        loggedAsleep = asleep;
    }
#else
    (void)mode;
    (void)asleep;
#endif
}
