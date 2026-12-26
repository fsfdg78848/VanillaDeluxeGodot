#pragma once

#include <cstddef>
#include <cstdint>

namespace vd::guest {

using Address = uint32_t;

enum class Access : uint8_t {
    Read,
    Write,
};

// A 32-bit address-space table for the original DS program's numeric addresses.
// Region storage remains owned by the caller; no host pointer is ever truncated.
class AddressSpace {
public:
    static constexpr size_t kMaxRegions = 32;

    bool map(Address base, void *host, size_t size, bool writable) noexcept;
    bool unmap(Address base, void *host) noexcept;

    void *resolve_bytes(Address address, size_t size, Access access = Access::Read) noexcept;
    const void *resolve_bytes(Address address, size_t size, Access access = Access::Read) const noexcept;

    bool encode(const void *host, Address &address, size_t size = 1) const noexcept;

    size_t region_count() const noexcept { return count_; }
    void clear() noexcept { count_ = 0; }

private:
    struct Region {
        Address base = 0;
        uint8_t *host = nullptr;
        size_t size = 0;
        bool writable = false;
    };

    Region regions_[kMaxRegions]{};
    size_t count_ = 0;
};

template <typename T>
T *resolve(AddressSpace &space, Address address, size_t count = 1, Access access = Access::Read) noexcept {
    if (count > static_cast<size_t>(-1) / sizeof(T)) {
        return nullptr;
    }
    void *memory = space.resolve_bytes(address, count * sizeof(T), access);
    if (!memory || (reinterpret_cast<uintptr_t>(memory) % alignof(T)) != 0) {
        return nullptr;
    }
    return static_cast<T *>(memory);
}

template <typename T>
const T *resolve(const AddressSpace &space, Address address, size_t count = 1,
                 Access access = Access::Read) noexcept {
    if (count > static_cast<size_t>(-1) / sizeof(T)) {
        return nullptr;
    }
    const void *memory = space.resolve_bytes(address, count * sizeof(T), access);
    if (!memory || (reinterpret_cast<uintptr_t>(memory) % alignof(T)) != 0) {
        return nullptr;
    }
    return static_cast<const T *>(memory);
}

// Runs deterministic checks used by CI and exposed through NsmbAndroidBridge.
bool self_test() noexcept;

} // namespace vd::guest
