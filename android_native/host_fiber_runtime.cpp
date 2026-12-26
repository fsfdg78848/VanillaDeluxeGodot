#include "host_fiber_runtime.h"

#include <cstdlib>
#include <cstring>
#include <limits>
#include <sys/mman.h>
#include <unistd.h>

extern "C" void vd_fiber_bootstrap_entry();
extern "C" [[noreturn]] void vd_fiber_bootstrap_c(vd::runtime::Fiber *fiber) noexcept;

namespace vd::runtime {

Fiber *Fiber::active_ = nullptr;

Fiber::~Fiber() {
    if (!running_) {
        destroy();
    }
}

bool Fiber::create(Entry entry, void *argument, size_t stack_bytes) noexcept {
    if (running_ || active_ == this || entry == nullptr || stack_bytes == 0) {
        return false;
    }
    if (ready_ && !destroy()) {
        return false;
    }

    const long page_result = sysconf(_SC_PAGESIZE);
    if (page_result <= 0) {
        return false;
    }
    const size_t page = static_cast<size_t>(page_result);
    if ((page & (page - 1)) != 0 || stack_bytes > std::numeric_limits<size_t>::max() - page) {
        return false;
    }
    const size_t rounded_stack = (stack_bytes + page - 1) & ~(page - 1);
    if (rounded_stack < 16u * 1024u || rounded_stack > std::numeric_limits<size_t>::max() - page) {
        return false;
    }
    const size_t total = page + rounded_stack;

    void *memory = mmap(nullptr, total, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED) {
        return false;
    }
    uint8_t *stack = static_cast<uint8_t *>(memory) + page;
    if (mprotect(stack, rounded_stack, PROT_READ | PROT_WRITE) != 0) {
        munmap(memory, total);
        return false;
    }

    std::memset(&context_, 0, sizeof(context_));
    std::memset(&host_context_, 0, sizeof(host_context_));
    mapping_ = memory;
    mapping_size_ = total;
    stack_size_ = rounded_stack;
    entry_ = entry;
    argument_ = argument;

    const uintptr_t top = reinterpret_cast<uintptr_t>(stack + rounded_stack) & ~static_cast<uintptr_t>(0x0f);
#if defined(__x86_64__)
    // RET enters the assembly trampoline with the SysV function-entry stack alignment.
    uintptr_t *initial_sp = reinterpret_cast<uintptr_t *>(top - 16);
    *initial_sp = reinterpret_cast<uintptr_t>(&vd_fiber_bootstrap_entry);
    context_.sp = reinterpret_cast<uintptr_t>(initial_sp);
    context_.gpr[2] = reinterpret_cast<uintptr_t>(this); // r12 is callee-saved.
    // Default x86-64 MXCSR and x87 control word for the first entry.
    context_.fpcr = 0x0000037f00001f80ull;
#elif defined(__aarch64__)
    context_.sp = top;
    context_.gpr[0] = reinterpret_cast<uintptr_t>(this); // x19 is restored by the trampoline.
    context_.gpr[11] = reinterpret_cast<uintptr_t>(&vd_fiber_bootstrap_entry); // x30 / LR.
#else
    munmap(mapping_, mapping_size_);
    mapping_ = nullptr;
    mapping_size_ = 0;
    stack_size_ = 0;
    entry_ = nullptr;
    argument_ = nullptr;
    return false;
#endif
    ready_ = true;
    running_ = false;
    finished_ = false;
    return true;
}

bool Fiber::resume() noexcept {
    if (!ready_ || finished_ || running_ || active_ != nullptr) {
        return false;
    }
    running_ = true;
    active_ = this;
    fiber_context_switch(&host_context_, &context_);
    active_ = nullptr;
    running_ = false;
    return true;
}

bool Fiber::yield() noexcept {
    if (active_ != this || !running_ || finished_) {
        return false;
    }
    active_ = nullptr;
    fiber_context_switch(&context_, &host_context_);
    return true;
}

bool Fiber::destroy() noexcept {
    if (running_ || active_ == this) {
        return false;
    }
    if (mapping_ != nullptr) {
        munmap(mapping_, mapping_size_);
    }
    mapping_ = nullptr;
    mapping_size_ = 0;
    stack_size_ = 0;
    entry_ = nullptr;
    argument_ = nullptr;
    ready_ = false;
    running_ = false;
    finished_ = false;
    std::memset(&context_, 0, sizeof(context_));
    std::memset(&host_context_, 0, sizeof(host_context_));
    return true;
}

[[noreturn]] void Fiber::run_entry() noexcept {
    if (entry_ != nullptr) {
        entry_(argument_);
    }
    finished_ = true;
    active_ = nullptr;
    fiber_context_switch(&context_, &host_context_);
    std::abort();
}

namespace {
struct FiberTestState {
    Fiber *fiber;
    int *step;
};

void fiber_test_entry(void *opaque) {
    FiberTestState *state = static_cast<FiberTestState *>(opaque);
    for (int next = 1; next <= 3; ++next) {
        *state->step = next;
        if (next != 3 && !state->fiber->yield()) {
            return;
        }
    }
}
} // namespace

bool fiber_runtime_self_test() noexcept {
#if !defined(__x86_64__) && !defined(__aarch64__)
    return false;
#else
    Fiber fiber;
    int step = 0;
    FiberTestState state{&fiber, &step};
    if (!fiber.create(fiber_test_entry, &state, 64u * 1024u)) {
        return false;
    }
    if (!fiber.resume() || step != 1 || fiber.finished()) {
        return false;
    }
    if (!fiber.resume() || step != 2 || fiber.finished()) {
        return false;
    }
    if (!fiber.resume() || step != 3 || !fiber.finished()) {
        return false;
    }
    return fiber.destroy();
#endif
}

} // namespace vd::runtime

extern "C" [[noreturn]] void vd_fiber_bootstrap_c(vd::runtime::Fiber *fiber) noexcept {
    fiber->run_entry();
}
