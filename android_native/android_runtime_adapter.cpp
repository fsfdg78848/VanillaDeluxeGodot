#include "android_runtime_adapter.h"

#include <cstring>

namespace vd::runtime {

namespace {
constexpr uint32_t kButtonMask = 0x0fffu;
constexpr uint32_t kTouchPressed = 0x80000000u;
constexpr uint8_t kMicThresholds[7] = {12, 24, 36, 48, 80, 128, 200};
}

void AndroidInputAdapter::set_button_mask(uint32_t pressed_mask) noexcept {
    buttons_.store(pressed_mask & kButtonMask, std::memory_order_release);
}

void AndroidInputAdapter::set_button(uint32_t button_mask, bool pressed) noexcept {
    button_mask &= kButtonMask;
    if (pressed) {
        buttons_.fetch_or(button_mask, std::memory_order_acq_rel);
    } else {
        buttons_.fetch_and(~button_mask, std::memory_order_acq_rel);
    }
}

bool AndroidInputAdapter::set_touch(int x, int y, bool pressed) noexcept {
    if (!pressed) {
        clear_touch();
        return true;
    }
    if (x < 0 || x > 255 || y < 0 || y > 191) {
        clear_touch();
        return false;
    }
    const uint32_t packed = kTouchPressed | (static_cast<uint32_t>(y) << 8) |
                            static_cast<uint32_t>(x);
    touch_.store(packed, std::memory_order_release);
    return true;
}

void AndroidInputAdapter::clear_touch() noexcept {
    touch_.store(0, std::memory_order_release);
}

void AndroidInputAdapter::set_microphone_level(uint8_t strength) noexcept {
    uint32_t level = 0;
    for (uint32_t i = 0; i < 7; ++i) {
        if (strength >= kMicThresholds[i]) {
            level = i + 1;
        }
    }
    microphone_.store(level, std::memory_order_release);
}

void AndroidInputAdapter::set_resumed(bool resumed) noexcept {
    resumed_.store(resumed, std::memory_order_release);
    if (!resumed) {
        buttons_.store(0, std::memory_order_release);
        touch_.store(0, std::memory_order_release);
        microphone_.store(0, std::memory_order_release);
    }
}

RuntimeInputFrame AndroidInputAdapter::sample() const noexcept {
    RuntimeInputFrame result{0, -1, -1};
    if (!resumed_.load(std::memory_order_acquire)) {
        return result;
    }
    result.pad_bits = buttons_.load(std::memory_order_acquire) |
                      (microphone_.load(std::memory_order_acquire) << 12);
    const uint32_t touch = touch_.load(std::memory_order_acquire);
    if ((touch & kTouchPressed) != 0) {
        result.touch_x = static_cast<int>(touch & 0xffu);
        result.touch_y = static_cast<int>((touch >> 8) & 0xffu);
    }
    if (!resumed_.load(std::memory_order_acquire)) {
        return RuntimeInputFrame{0, -1, -1};
    }
    return result;
}

bool runtime_adapter_self_test() noexcept {
    AndroidInputAdapter input;
    if (input.sample().pad_bits != 0 || input.sample().touch_x != -1) {
        return false;
    }
    input.set_resumed(true);
    input.set_button_mask(kButtonA | kButtonLeft | kButtonX);
    input.set_button(kButtonA, false);
    if (!input.set_touch(120, 80, true)) {
        return false;
    }
    input.set_microphone_level(150);
    RuntimeInputFrame frame = input.sample();
    if (frame.pad_bits != (kButtonLeft | kButtonX | (6u << 12)) ||
        frame.touch_x != 120 || frame.touch_y != 80) {
        return false;
    }
    if (input.set_touch(256, 80, true) || input.sample().touch_x != -1) {
        return false;
    }
    input.set_resumed(false);
    frame = input.sample();
    if (frame.pad_bits != 0 || frame.touch_x != -1 || frame.touch_y != -1) {
        return false;
    }

    PcmSampleRing<8> ring;
    const int16_t first[] = {1, 2, 3, 4, 5, 6};
    const int16_t second[] = {7, 8, 9, 10, 11, 12};
    int16_t out[8]{};
    if (ring.available() != 0 || !ring.push(first, 6) || ring.push(second, 6)) {
        return false;
    }
    if (ring.pop(out, 5) != 5 || out[0] != 1 || out[4] != 5 ||
        !ring.push(second, 6) || ring.available() != 7) {
        return false;
    }
    if (ring.pop(out, 8) != 7 || out[0] != 6 || out[1] != 7 ||
        out[6] != 12 || ring.available() != 0) {
        return false;
    }
    return true;
}

} // namespace vd::runtime
