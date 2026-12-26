#include "ds_runtime_memory.h"

#include "ds_memory_layout.h"

#include <cstdlib>
#include <cstring>

namespace vd::ds {

RuntimeMemory::~RuntimeMemory() {
    shutdown();
}

bool RuntimeMemory::initialize() noexcept {
    if (is_ready()) return true;
    shutdown();

    size_t count = 0;
    const Region *catalog = regions(count);
    if (!catalog || count != 7 || !validate_layout()) return false;

    low_memory_ = std::calloc(1, catalog[0].host_allocation_size);
    main_arena_ = std::calloc(1, catalog[1].host_allocation_size);
    shared_work_ = std::calloc(1, catalog[2].host_allocation_size);
    io_registers_ = std::calloc(1, catalog[3].host_allocation_size);
    palette_memory_ = std::calloc(1, catalog[4].host_allocation_size);
    vram_ = std::calloc(1, catalog[5].host_allocation_size);
    oam_ = std::calloc(1, catalog[6].host_allocation_size);

    if (!low_memory_ || !main_arena_ || !shared_work_ || !io_registers_ ||
        !palette_memory_ || !vram_ || !oam_) {
        shutdown();
        return false;
    }

    const HostBackings backings{
        {low_memory_, catalog[0].host_allocation_size},
        {main_arena_, catalog[1].host_allocation_size},
        {shared_work_, catalog[2].host_allocation_size},
        {io_registers_, catalog[3].host_allocation_size},
        {palette_memory_, catalog[4].host_allocation_size},
        {vram_, catalog[5].host_allocation_size},
        {oam_, catalog[6].host_allocation_size},
    };
    if (!bindings_.bind(backings)) {
        shutdown();
        return false;
    }
    return true;
}

void RuntimeMemory::shutdown() noexcept {
    bindings_.clear();
    std::free(low_memory_);
    std::free(main_arena_);
    std::free(shared_work_);
    std::free(io_registers_);
    std::free(palette_memory_);
    std::free(vram_);
    std::free(oam_);
    low_memory_ = nullptr;
    main_arena_ = nullptr;
    shared_work_ = nullptr;
    io_registers_ = nullptr;
    palette_memory_ = nullptr;
    vram_ = nullptr;
    oam_ = nullptr;
}

void RuntimeMemory::reset() noexcept {
    if (!is_ready()) return;
    std::memset(low_memory_, 0, 0x8040);
    std::memset(main_arena_, 0, 0x2afe20);
    std::memset(shared_work_, 0, 0x1000);
    std::memset(io_registers_, 0, 0x2000);
    std::memset(palette_memory_, 0, 0x800);
    std::memset(vram_, 0, 0x8a4000);
    std::memset(oam_, 0, 0x800);
}

bool RuntimeMemory::is_ready() const noexcept {
    return low_memory_ && main_arena_ && shared_work_ && io_registers_ &&
           palette_memory_ && vram_ && oam_ && bindings_.is_bound();
}

bool runtime_memory_self_test() noexcept {
    RuntimeMemory memory;
    if (!memory.initialize() || !memory.is_ready()) return false;

    uint32_t *word = memory.bindings().resolve<uint32_t>(
        0x021901e0u, 1, guest::Access::Write);
    uint8_t *io = static_cast<uint8_t *>(
        memory.bindings().resolve_bytes(0x04000010u, 1, guest::Access::Write));
    if (!word || !io) return false;

    *word = 0x12345678u;
    *io = 0x5au;
    if (*memory.bindings().resolve<uint32_t>(0x021901e0u) != 0x12345678u ||
        *static_cast<const uint8_t *>(memory.bindings().resolve_bytes(0x04000010u)) != 0x5au) {
        return false;
    }

    // A second initialize must retain the same memory and data.
    if (!memory.initialize() ||
        *memory.bindings().resolve<uint32_t>(0x021901e0u) != 0x12345678u) {
        return false;
    }

    memory.reset();
    if (*memory.bindings().resolve<uint32_t>(0x021901e0u) != 0 ||
        *static_cast<const uint8_t *>(memory.bindings().resolve_bytes(0x04000010u)) != 0) {
        return false;
    }

    memory.shutdown();
    return !memory.is_ready() &&
           memory.bindings().resolve_bytes(0x04000010u) == nullptr;
}

} // namespace vd::ds
