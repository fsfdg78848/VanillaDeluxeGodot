#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace vd::runtime {

// These bit positions are the values consumed by services_frame() in the
// original host core. That function turns pressed-high bits into DS active-low
// KEYINPUT register values.
enum DsButton : uint32_t {
    kButtonA = 1u << 0,
    kButtonB = 1u << 1,
    kButtonSelect = 1u << 2,
    kButtonStart = 1u << 3,
    kButtonRight = 1u << 4,
    kButtonLeft = 1u << 5,
    kButtonUp = 1u << 6,
    kButtonDown = 1u << 7,
    kButtonR = 1u << 8,
    kButtonL = 1u << 9,
    kButtonX = 1u << 10,
    kButtonY = 1u << 11,
};

struct RuntimeInputFrame {
    uint32_t pad_bits;
    int touch_x;
    int touch_y;
};

class AndroidInputAdapter {
public:
    void set_button_mask(uint32_t pressed_mask) noexcept;
    void set_button(uint32_t button_mask, bool pressed) noexcept;
    bool set_touch(int x, int y, bool pressed) noexcept;
    void clear_touch() noexcept;
    void set_microphone_level(uint8_t strength) noexcept;
    void set_resumed(bool resumed) noexcept;

    RuntimeInputFrame sample() const noexcept;

private:
    std::atomic<uint32_t> buttons_{0};
    std::atomic<uint32_t> touch_{0};
    std::atomic<uint32_t> microphone_{0};
    std::atomic<bool> resumed_{false};
};

// Single-producer/single-consumer PCM queue for a future Android audio callback.
// push() is all-or-nothing; pop() returns the number of samples actually read.
template <size_t Capacity>
class PcmSampleRing {
    static_assert(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0,
                  "PCM ring capacity must be a power of two");

public:
    bool push(const int16_t *samples, size_t count) noexcept {
        if (samples == nullptr || count == 0 || count > Capacity) {
            return false;
        }
        const size_t write = write_.load(std::memory_order_relaxed);
        const size_t read = read_.load(std::memory_order_acquire);
        if (count > Capacity - (write - read)) {
            return false;
        }
        for (size_t i = 0; i < count; ++i) {
            samples_[(write + i) & (Capacity - 1)] = samples[i];
        }
        write_.store(write + count, std::memory_order_release);
        return true;
    }

    size_t pop(int16_t *output, size_t count) noexcept {
        if (output == nullptr || count == 0) {
            return 0;
        }
        const size_t read = read_.load(std::memory_order_relaxed);
        const size_t write = write_.load(std::memory_order_acquire);
        const size_t available = write - read;
        const size_t take = available < count ? available : count;
        for (size_t i = 0; i < take; ++i) {
            output[i] = samples_[(read + i) & (Capacity - 1)];
        }
        read_.store(read + take, std::memory_order_release);
        return take;
    }

    size_t available() const noexcept {
        const size_t write = write_.load(std::memory_order_acquire);
        const size_t read = read_.load(std::memory_order_acquire);
        const size_t count = write - read;
        return count > Capacity ? Capacity : count;
    }

    // Only call when the producer and consumer are both stopped.
    void reset() noexcept {
        read_.store(0, std::memory_order_relaxed);
        write_.store(0, std::memory_order_relaxed);
    }

private:
    alignas(64) std::atomic<size_t> read_{0};
    alignas(64) std::atomic<size_t> write_{0};
    int16_t samples_[Capacity]{};
};

bool runtime_adapter_self_test() noexcept;

} // namespace vd::runtime
