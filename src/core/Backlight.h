#pragma once
#include <stdint.h>

namespace kb {

// Keyboard backlight state: original semantics of 0x01/0x02/ALT+B plus sleep/wake.
class Backlight {
public:
    void setDuty(uint8_t duty);      // 0x01
    void setAltBDuty(uint8_t duty);  // 0x02, only accepted if > 30
    void toggleAltB();               // ALT+B (also ends sleep and lights up)
    void sleep();                    // 0x05
    void wake();                     // 0x06
    uint8_t output() const { return output_; }  // current PWM value
    bool asleep() const { return asleep_; }

private:
    void show(uint8_t value);

    uint8_t duty_ = 0;        // last value set by 0x01 (original: kb_brightness_duty)
    uint8_t altBDuty_ = 127;  // original: kb_brightness_setting_duty
    bool on_ = false;         // original: BL_state
    uint8_t output_ = 0;
    bool asleep_ = false;
    uint8_t restore_ = 0;     // output to restore on wake
};

}  // namespace kb
