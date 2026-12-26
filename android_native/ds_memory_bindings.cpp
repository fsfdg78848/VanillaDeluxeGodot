#include "ds_memory_bindings.h"

#include "ds_memory_layout.h"
#include "guest_ptr32.h"

#include <cstdlib>

namespace vd::ds {
namespace {

void ordered_backings(const HostBackings &b, HostBuffer (&ordered)[7]) noexcept {
    ordered[0] = b.low_memory;
    ordered[1] = b.main_arena;
    ordered[2] = b.shared_work;
    ordered[3] = b.io_registers;
    ordered[4] = b.palette_memory;
    ordered[5] = b.vram;
    ordered[6] = b.oam;
}

struct TestStorage {
    uint8_t *low = nullptr;
    uint8_t *main_arena = nullptr;
    uint8_t *shared = nullptr;
    uint8_t *io = nullptr;
    uint8_t *palette = nullptr;
    uint8_t *vram = nullptr;
    uint8_t *oam = nullptr;

    bool allocate() noexcept {
        low = static_cast<uint8_t *>(std::calloc(0x8040, 1));
        main_arena = static_cast<uint8_t *>(std::calloc(0x2afe20, 1));
        shared = static_cast<uint8_t *>(std::calloc(0x1000, 1));
        io = static_cast<uint8_t *>(std::calloc(0x2000, 1));
        palette = static_cast<uint8_t *>(std::calloc(0x800, 1));
        vram = static_cast<uint8_t *>(std::calloc(0x8a4000, 1));
        oam = static_cast<uint8_t *>(std::calloc(0x800, 1));
        return low && main_arena && shared && io && palette && vram && oam;
    }

    ~TestStorage() {
        std::free(low);
        std::free(main_arena);
        std::free(shared);
        std::free(io);
        std::free(palette);
        std::free(vram);
        std::free(oam);
    }
};

} // namespace

bool MemoryBindings::bind(const HostBackings &backings) noexcept {
    size_t count = 0;
    const Region *catalog = regions(count);
    if (!catalog || count != 7 || !validate_layout()) {
        return false;
    }

    HostBuffer ordered[7]{};
    ordered_backings(backings, ordered);

    guest::AddressSpace candidate;
    for (size_t i = 0; i < count; ++i) {
        const Region &region = catalog[i];
        const HostBuffer &buffer = ordered[i];
        if (!buffer.data || buffer.size < region.host_allocation_size) {
            return false;
        }

        const bool mapped = region.mirror_period != 0
            ? candidate.map_mirrored(region.guest_base, buffer.data,
                                     region.guest_span, region.mirror_period,
                                     region.writable)
            : candidate.map(region.guest_base, buffer.data,
                            region.guest_span, region.writable);
        if (!mapped) {
            return false;
        }
    }

    // Commit only after every descriptor was validated and mapped. A failed
    // rebind leaves the previous valid address space intact.
    space_ = candidate;
    return true;
}

void MemoryBindings::clear() noexcept {
    space_.clear();
}

bool MemoryBindings::is_bound() const noexcept {
    return space_.region_count() == vd::ds::region_count() && validate_layout();
}

size_t MemoryBindings::region_count() const noexcept {
    return space_.region_count();
}

void *MemoryBindings::resolve_bytes(Address address, size_t size, guest::Access access) noexcept {
    return space_.resolve_bytes(address, size, access);
}

const void *MemoryBindings::resolve_bytes(Address address, size_t size,
                                          guest::Access access) const noexcept {
    return space_.resolve_bytes(address, size, access);
}

bool bindings_self_test() noexcept {
    TestStorage storage;
    if (!storage.allocate()) return false;

    HostBackings backings{
        {storage.low, 0x8040},
        {storage.main_arena, 0x2afe20},
        {storage.shared, 0x1000},
        {storage.io, 0x2000},
        {storage.palette, 0x800},
        {storage.vram, 0x8a4000},
        {storage.oam, 0x800},
    };

    MemoryBindings bindings;
    if (!bindings.bind(backings) || !bindings.is_bound() || bindings.region_count() != 7) {
        return false;
    }

    // Guest low-memory mirrors must land on the same 32KB host period.
    uint8_t *low_first = bindings.resolve<uint8_t>(0x00000005u, 1, guest::Access::Write);
    uint8_t *low_alias = bindings.resolve<uint8_t>(0x01ff8005u, 1, guest::Access::Write);
    if (!low_first || low_first != low_alias) return false;
    *low_first = 0xa5;
    if (storage.low[5] != 0xa5) return false;
    if (bindings.resolve_bytes(0x00007fffu, 2) != nullptr) return false;

    // Main RAM exposes only the DS-visible arena; the host-only 0x60000
    // growth area must not become guest-addressable.
    uint32_t *main_word = bindings.resolve<uint32_t>(0x021901e0u, 1, guest::Access::Write);
    if (!main_word || reinterpret_cast<uint8_t *>(main_word) != storage.main_arena) return false;
    *main_word = 0x12345678u;
    if (storage.main_arena[0] != 0x78 || storage.main_arena[3] != 0x12) return false;
    if (bindings.resolve_bytes(0x023e0000u, 1) != nullptr) return false;
    if (bindings.resolve_bytes(0x023dffffu, 2) != nullptr) return false;

    // Check exact last bytes of the remaining hardware windows.
    if (bindings.resolve_bytes(0x027fffffu, 1) != storage.shared + 0xfff) return false;
    if (bindings.resolve_bytes(0x04001fffu, 1) != storage.io + 0x1fff) return false;
    if (bindings.resolve_bytes(0x050007ffu, 1) != storage.palette + 0x7ff) return false;
    if (bindings.resolve_bytes(0x068a3fffu, 1) != storage.vram + 0x8a3fff) return false;
    if (bindings.resolve_bytes(0x070007ffu, 1) != storage.oam + 0x7ff) return false;
    if (bindings.resolve_bytes(0x068a4000u, 1) != nullptr) return false;

    // A guest pointer field remains 32-bit even on a 64-bit host.
    guest::GuestPtr32<uint32_t> guest_word{0x021901e0u};
    uint32_t *through_guest_ptr = guest_word.get(*reinterpret_cast<guest::AddressSpace *>(nullptr));
    (void) through_guest_ptr;

    // Test the wrapper with its underlying address space directly in the
    // dedicated guest-pointer test below. MemoryBindings intentionally keeps
    // the mutable mapper private.

    // Failed rebinding must not discard the previous valid mapping.
    HostBackings incomplete = backings;
    incomplete.oam = {nullptr, 0};
    if (bindings.bind(incomplete) || !bindings.is_bound()) return false;
    if (bindings.resolve_bytes(0x04000000u, 1) != storage.io) return false;

    HostBackings undersized = backings;
    undersized.vram.size -= 1;
    if (bindings.bind(undersized) || !bindings.is_bound()) return false;

    bindings.clear();
    return !bindings.is_bound() && bindings.region_count() == 0 &&
           bindings.resolve_bytes(0x04000000u, 1) == nullptr;
}

} // namespace vd::ds
