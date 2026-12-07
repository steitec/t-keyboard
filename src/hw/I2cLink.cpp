#include "I2cLink.h"
#include <Wire.h>

namespace hw {
namespace {
constexpr uint8_t kAddress = 0x55;
constexpr int kSdaPin = 2;
constexpr int kSclPin = 10;
constexpr size_t kMaxWrite = 16;
}  // namespace

I2cLink* I2cLink::instance_ = nullptr;

void I2cLink::begin(kb::Protocol& protocol) {
    protocol_ = &protocol;
    instance_ = this;
    Wire.onReceive(onReceive);
    Wire.onRequest(onRequest);
    Wire.begin(kAddress, kSdaPin, kSclPin, 100000UL);
}

void I2cLink::onReceive(int len) {
    uint8_t buf[kMaxWrite];
    size_t n = 0;
    while (Wire.available()) {
        const int b = Wire.read();
        if (b >= 0 && n < kMaxWrite) buf[n++] = static_cast<uint8_t>(b);
    }
    (void)len;
    instance_->withLock([&](kb::Protocol& p) { p.onReceive(buf, n); });
}

void I2cLink::onRequest() {
    uint8_t buf[kb::kMaxResponse];
    size_t n = 0;
    instance_->withLock([&](kb::Protocol& p) { n = p.onRequest(buf); });
    Wire.write(buf, n);
}

}  // namespace hw
