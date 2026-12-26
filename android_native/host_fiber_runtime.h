#pragma once

#include <cstddef>
#include <cstdint>

namespace vd::runtime {

// Register state shared by the x86-64 CI backend and the Android AArch64 backend.
// The DS guest OSThread32 remains a separate 0xc0-byte guest-memory structure.
struct alignas(16) FiberContext {
    uintptr_t sp;
    uint64_t gpr[12];
    uint64_t fp[8];
    uint64_t fpcr;
    uint64_t fpsr;
};

static_assert(offsetof(FiberContext, sp) == 0, "fiber SP offset changed");
static_assert(offsetof(FiberContext, gpr) == 8, "fiber GPR offset changed");
static_assert(offsetof(FiberContext, fp) == 104, "fiber FP offset changed");
static_assert(offsetof(FiberContext, fpcr) == 168, "fiber FP control offset changed");
static_assert(offsetof(FiberContext, fpsr) == 176, "fiber FP status offset changed");
static_assert(sizeof(FiberContext) == 192, "fiber context size changed");

extern "C" void fiber_context_switch(FiberContext *from, const FiberContext *to) noexcept;

class Fiber {
public:
    using Entry = void (*)(void *);

    Fiber() noexcept = default;
    ~Fiber();

    Fiber(const Fiber &) = delete;
    Fiber &operator=(const Fiber &) = delete;
    Fiber(Fiber &&) = delete;
    Fiber &operator=(Fiber &&) = delete;

    bool create(Entry entry, void *argument, size_t stack_bytes = 1u << 20) noexcept;
    bool resume() noexcept;
    bool yield() noexcept;
    bool destroy() noexcept;

    bool ready() const noexcept { return ready_; }
    bool running() const noexcept { return running_; }
    bool finished() const noexcept { return finished_; }
    size_t stack_size() const noexcept { return stack_size_; }

    // Called only by the architecture bootstrap trampoline.
    [[noreturn]] void run_entry() noexcept;

private:
    static Fiber *active_;

    FiberContext context_{};
    FiberContext host_context_{};
    void *mapping_ = nullptr;
    size_t mapping_size_ = 0;
    size_t stack_size_ = 0;
    Entry entry_ = nullptr;
    void *argument_ = nullptr;
    bool ready_ = false;
    bool running_ = false;
    bool finished_ = false;
};

bool fiber_runtime_self_test() noexcept;

} // namespace vd::runtime
