#include "Backlight.h"

namespace kb {

void Backlight::show(uint8_t value) {
    if (asleep_) restore_ = value;
    else output_ = value;
}

void Backlight::setDuty(uint8_t duty) {
    duty_ = duty;
    on_ = duty > 0;
    show(duty);
}

void Backlight::setAltBDuty(uint8_t duty) {
    if (duty > 30) altBDuty_ = duty;
}

void Backlight::toggleAltB() {
    if (asleep_) return;  // waking is the app's decision
    if (on_) {
        on_ = false;
        show(0);
    } else {
        on_ = true;
        show(duty_ == 0 ? altBDuty_ : duty_);
    }
}

void Backlight::sleep() {
    if (asleep_) return;
    restore_ = output_;
    output_ = 0;
    asleep_ = true;
}

void Backlight::wake() {
    if (!asleep_) return;
    asleep_ = false;
    output_ = restore_;
    on_ = output_ > 0;
}

}  // namespace kb
