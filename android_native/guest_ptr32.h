#pragma once

#include "guest_address_space.h"

#include <cstdint>
#include <type_traits>

namespace vd::guest {

// Serialized game/DS pointers are numeric 32-bit guest addresses, not host
// pointers. Resolve them only through an AddressSpace; never cast them.
template <typename T>
struct GuestPtr32 {
    uint32_t address = 0;

    // Zero is the conventional null encoding only for fields whose guest ABI
    // defines it that way. The DS low-memory mirror can legitimately resolve
    // guest address zero, so is_null() must not replace a mapping lookup.
    bool is_null() const noexcept { return address == 0; }

    T *get(AddressSpace &space, size_t count = 1,
           Access access = Access::Read) const noexcept {
        return resolve<T>(space, address, count, access);
    }

    const T *get(const AddressSpace &space, size_t count = 1,
                 Access access = Access::Read) const noexcept {
        return resolve<T>(space, address, count, access);
    }
};

// Guest code/function addresses are numeric 32-bit values. They are not data
// pointers and must be resolved by a future executable-code/dispatch layer.
struct GuestCodePtr32 {
    uint32_t address = 0;

    bool is_null() const noexcept { return address == 0; }
};

template <typename T>
struct GuestSpan32 {
    GuestPtr32<T> data;
    uint32_t count = 0;
};

static_assert(sizeof(GuestPtr32<uint8_t>) == sizeof(uint32_t),
              "guest pointer storage must remain exactly 32-bit");
static_assert(sizeof(GuestSpan32<uint8_t>) == 2 * sizeof(uint32_t),
              "guest span storage must remain two 32-bit fields");
static_assert(sizeof(GuestCodePtr32) == sizeof(uint32_t),
              "guest code addresses must remain exactly 32-bit");
static_assert(std::is_trivially_copyable<GuestPtr32<uint8_t>>::value,
              "guest pointer wrappers must be serializable POD values");

} // namespace vd::guest
