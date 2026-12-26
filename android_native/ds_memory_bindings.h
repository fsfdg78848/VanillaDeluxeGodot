#pragma once

#include "guest_address_space.h"
#include "guest_ptr32.h"

#include <cstddef>
#include <cstdint>

namespace vd::ds {

struct HostBuffer {
    void *data = nullptr;
    size_t size = 0;
};

// The field order matches the seven source-backed entries returned by regions().
struct HostBackings {
    HostBuffer low_memory;
    HostBuffer main_arena;
    HostBuffer shared_work;
    HostBuffer io_registers;
    HostBuffer palette_memory;
    HostBuffer vram;
    HostBuffer oam;
};

// Builds a checked guest-address view over caller-owned host buffers.
// This class never allocates, frees, or takes ownership of backing storage.
class MemoryBindings {
public:
    bool bind(const HostBackings &backings) noexcept;
    void clear() noexcept;

    bool is_bound() const noexcept;
    size_t region_count() const noexcept;

    void *resolve_bytes(guest::Address address, size_t size,
                        guest::Access access = guest::Access::Read) noexcept;
    const void *resolve_bytes(guest::Address address, size_t size,
                              guest::Access access = guest::Access::Read) const noexcept;

    template <typename T>
    T *resolve(guest::Address address, size_t count = 1,
               guest::Access access = guest::Access::Read) noexcept {
        return guest::resolve<T>(space_, address, count, access);
    }

    template <typename T>
    const T *resolve(guest::Address address, size_t count = 1,
                     guest::Access access = guest::Access::Read) const noexcept {
        return guest::resolve<T>(space_, address, count, access);
    }

    template <typename T>
    T *resolve(const guest::GuestPtr32<T> &pointer, size_t count = 1,
               guest::Access access = guest::Access::Read) noexcept {
        return pointer.get(space_, count, access);
    }

    template <typename T>
    const T *resolve(const guest::GuestPtr32<T> &pointer, size_t count = 1,
                     guest::Access access = guest::Access::Read) const noexcept {
        return pointer.get(space_, count, access);
    }

private:
    guest::AddressSpace space_;
};

// CI self-test uses separately allocated stand-in buffers. The Android bridge
// reports this as an API test, not as live game-core memory being bound.
bool bindings_self_test() noexcept;

} // namespace vd::ds
