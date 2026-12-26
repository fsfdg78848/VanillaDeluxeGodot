#pragma once

#include "ds_memory_bindings.h"

#include <cstddef>
#include <cstdint>

namespace vd::ds {

// Owns the seven persistent DS-visible memory backings for one Android runtime.
// The guest address map is bound to these allocations and never to test buffers.
class RuntimeMemory {
public:
    RuntimeMemory() noexcept = default;
    ~RuntimeMemory();
    RuntimeMemory(const RuntimeMemory &) = delete;
    RuntimeMemory &operator=(const RuntimeMemory &) = delete;

    bool initialize() noexcept;
    void shutdown() noexcept;
    void reset() noexcept;
    bool is_ready() const noexcept;
    MemoryBindings &bindings() noexcept { return bindings_; }
    const MemoryBindings &bindings() const noexcept { return bindings_; }

private:
    void *low_memory_ = nullptr;
    void *main_arena_ = nullptr;
    void *shared_work_ = nullptr;
    void *io_registers_ = nullptr;
    void *palette_memory_ = nullptr;
    void *vram_ = nullptr;
    void *oam_ = nullptr;
    MemoryBindings bindings_;
};

// Exercises the same owned RuntimeMemory used by the bridge, including
// persistence across calls and a full reset. CI only.
bool runtime_memory_self_test() noexcept;

} // namespace vd::ds
