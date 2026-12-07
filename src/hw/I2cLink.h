#pragma once
#include <Arduino.h>
#include "Protocol.h"

namespace hw {

// Connects the Wire slave (0x55) to the protocol core. Every access to the core,
// from the I2C callbacks and from loop(), goes through withLock().
class I2cLink {
public:
    void begin(kb::Protocol& protocol);

    template <class F>
    void withLock(F f) {
        portENTER_CRITICAL(&mux_);
        f(*protocol_);
        portEXIT_CRITICAL(&mux_);
    }

private:
    static void onReceive(int len);
    static void onRequest();

    static I2cLink* instance_;
    kb::Protocol* protocol_ = nullptr;
    portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};

}  // namespace hw
