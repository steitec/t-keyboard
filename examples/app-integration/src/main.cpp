// Example app for the LilyGO T-Deck: reads the keyboard with the TDeckKeyboard driver and
// switches screen and keyboard light off after 15 s without input. Any key wakes both.
// Works with the T-Keyboard firmware and with LilyGO's original keyboard firmware.
#include <Arduino.h>
#include <Wire.h>
#include "TDeckKeyboard.h"

namespace {
constexpr int kPowerOnPin = 10;   // powers keyboard, LoRa, ...
constexpr int kScreenLightPin = 42;
constexpr int kSdaPin = 18;
constexpr int kSclPin = 8;
constexpr uint32_t kIdleMs = 15000;

TDeckKeyboard keyboard;
uint32_t lastInputMs = 0;
bool screenOn = true;
uint8_t wakeKey = TDeckKeyboard::kNoKey;  // the key that woke us: swallow its release too

void setScreen(bool on) {
    if (on == screenOn) return;
    screenOn = on;
    digitalWrite(kScreenLightPin, on ? HIGH : LOW);
    if (on) keyboard.wake();
    else keyboard.sleep();
}
}  // namespace

void setup() {
    Serial.begin(115200);
    pinMode(kPowerOnPin, OUTPUT);
    digitalWrite(kPowerOnPin, HIGH);
    pinMode(kScreenLightPin, OUTPUT);
    digitalWrite(kScreenLightPin, HIGH);
    delay(500);  // the keyboard controller needs a moment after power-on
    Wire.begin(kSdaPin, kSclPin);

    if (!keyboard.begin(Wire)) {
        Serial.println("No keyboard found");
        return;
    }
    Serial.println(keyboard.hasNewFirmware() ? "T-Keyboard firmware: events, sleep/wake"
                                             : "Original keyboard firmware: characters only");
    keyboard.setBrightness(128);
    lastInputMs = millis();
}

void loop() {
    TDeckKeyboard::Event ev;
    while (keyboard.poll(ev)) {
        lastInputMs = millis();
        if (!screenOn) {
            setScreen(true);  // a key wakes the device ...
            wakeKey = ev.key;
            continue;         // ... but is not typed
        }
        if (!ev.pressed && ev.key == wakeKey) {
            wakeKey = TDeckKeyboard::kNoKey;
            continue;
        }
        if (ev.key != TDeckKeyboard::kNoKey) {
            Serial.printf("key %u %s", ev.key, ev.pressed ? "pressed " : "released");
            if (ev.ch) Serial.printf("  '%c'", ev.ch);
            Serial.println();
        } else if (ev.ch) {
            Serial.printf("char '%c'\n", ev.ch);  // original firmware
        }
    }
    if (screenOn && millis() - lastInputMs > kIdleMs) setScreen(false);
    delay(10);
}
