// Checks the T-Keyboard protocol from the T-Deck's ESP32-S3.
// Results go to the USB serial console; some checks need you to look at the keyboard.
#include <Arduino.h>
#include <Wire.h>

namespace {
constexpr uint8_t kKbAddr = 0x55;
constexpr int kPowerOnPin = 10;
constexpr int kSdaPin = 18;
constexpr int kSclPin = 8;
constexpr uint32_t kWatchMs = 20000;

int failures = 0;

void report(const char* name, bool ok, const String& detail = "") {
    Serial.printf("%s  %s %s\n", ok ? "PASS" : "FAIL", name, detail.c_str());
    if (!ok) ++failures;
}

bool writeBytes(std::initializer_list<uint8_t> bytes, bool stop = true) {
    Wire.beginTransmission(kKbAddr);
    for (uint8_t b : bytes) Wire.write(b);
    return Wire.endTransmission(stop) == 0;
}

int readBytes(uint8_t* out, uint8_t n) {
    const uint8_t got = Wire.requestFrom(kKbAddr, n);
    for (uint8_t i = 0; i < got; ++i) out[i] = Wire.read();
    return got;
}

String hex(const uint8_t* b, int n) {
    String s;
    for (int i = 0; i < n; ++i) s += String(b[i], HEX) + " ";
    return s;
}

void drain() {
    uint8_t b = 0;
    for (int i = 0; i < 64; ++i) {
        if (readBytes(&b, 1) != 1 || b == 0) break;
    }
}

void runChecks(uint32_t hz) {
    Wire.setClock(hz);
    Serial.printf("\n=== I2C %lu Hz ===\n", static_cast<unsigned long>(hz));
    uint8_t b[5] = {};

    writeBytes({0x04});
    int n = readBytes(b, 1);
    report("0x04 + read (stop) -> 00", n == 1 && b[0] == 0x00, hex(b, n));

    writeBytes({0x08});
    n = readBytes(b, 2);
    report("0x08 -> C3 01", n == 2 && b[0] == 0xC3 && b[1] == 0x01, hex(b, n));

    // Repeated start (write without STOP, then read). The Arduino-ESP32 2.0.17 slave may
    // answer the read before it processes the write; docs/PROTOCOL.md requires a STOP.
    // These checks show whether that limitation exists on the device.
    writeBytes({0x08});           // leave a version reply pending ...
    writeBytes({0x04}, false);    // ... 0x04 must cancel it before the read
    n = readBytes(b, 1);
    report("[repeated start] 0x08, 0x04 + read -> 00", n == 1 && b[0] == 0x00, hex(b, n));
    writeBytes({0x04});
    readBytes(b, 2);

    writeBytes({0x08}, false);
    n = readBytes(b, 2);
    report("[repeated start] 0x08 + read -> C3 01", n == 2 && b[0] == 0xC3 && b[1] == 0x01, hex(b, n));
    writeBytes({0x04});           // clean up a version reply that may still be pending

    writeBytes({0x03});
    n = readBytes(b, 5);
    report("raw mode 5 bytes (no key pressed)", n == 5 && (b[0] | b[1] | b[2] | b[3] | b[4]) == 0, hex(b, n));
    writeBytes({0x04});
}

void lightChecks() {
    Serial.println("\n--- Backlight: watch the keyboard ---");
    writeBytes({0x01, 0x80});
    Serial.println("0x01 0x80: backlight ON (half) for 2 s");
    delay(2000);
    writeBytes({0x05});
    Serial.println("0x05 sleep: backlight OFF for 2 s");
    delay(2000);
    writeBytes({0x01, 0xFF});
    Serial.println("0x01 0xFF while asleep: must stay OFF for 2 s");
    delay(2000);
    writeBytes({0x06});
    Serial.println("0x06 wake: backlight ON (full) for 2 s");
    delay(2000);
    writeBytes({0x01, 0x00});
}

void watchEvents() {
    Serial.printf("\n--- Event mode for %lu s: press, hold, release keys ---\n", kWatchMs / 1000);
    writeBytes({0x07});
    const uint32_t start = millis();
    while (millis() - start < kWatchMs) {
        uint8_t ev = 0;
        if (readBytes(&ev, 1) == 1 && ev != 0) {
            if (ev == 0x7F) Serial.println("OVF");
            else Serial.printf("%c%u\n", (ev & 0x80) ? 'R' : 'P', (ev & 0x7F) - 1);
        }
        delay(5);
    }
    writeBytes({0x04});
}

void watchChars() {
    Serial.printf("\n--- Key mode for %lu s: type ---\n", kWatchMs / 1000);
    drain();
    const uint32_t start = millis();
    while (millis() - start < kWatchMs) {
        uint8_t c = 0;
        if (readBytes(&c, 1) == 1 && c != 0) Serial.printf("char 0x%02X '%c'\n", c, isprint(c) ? c : '.');
        delay(5);
    }
}
}  // namespace

void setup() {
    Serial.begin(115200);
    pinMode(kPowerOnPin, OUTPUT);
    digitalWrite(kPowerOnPin, HIGH);
    delay(3000);  // time to open the serial monitor; keyboard boots meanwhile
    Wire.begin(kSdaPin, kSclPin);

    Serial.println("T-Keyboard S3 tester");
    runChecks(100000);
    runChecks(400000);
    lightChecks();
    watchEvents();
    watchChars();
    Serial.printf("\nDone: %d automatic check(s) failed. Reset to run again.\n", failures);
}

void loop() { delay(1000); }
