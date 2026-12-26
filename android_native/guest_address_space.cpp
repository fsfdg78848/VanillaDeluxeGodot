#include "guest_address_space.h"

#include <limits>

namespace vd::guest {
namespace {

constexpr uint64_t kAddressLimit = uint64_t{1} << 32;

bool range_end(Address base, size_t size, uint64_t &end) noexcept {
    if (size == 0) {
        return false;
    }
    const uint64_t span = static_cast<uint64_t>(size);
    if (span > kAddressLimit - static_cast<uint64_t>(base)) {
        return false;
    }
    end = static_cast<uint64_t>(base) + span;
    return true;
}

bool host_range_end(const void *host, size_t size, uintptr_t &begin, uintptr_t &end) noexcept {
    if (!host || size == 0) {
        return false;
    }
    begin = reinterpret_cast<uintptr_t>(host);
    if (size > std::numeric_limits<uintptr_t>::max() - begin) {
        return false;
    }
    end = begin + size;
    return true;
}

} // namespace

bool AddressSpace::map(Address base, void *host, size_t size, bool writable) noexcept {
    uint64_t end = 0;
    uintptr_t host_begin = 0, host_end = 0;
    if (!range_end(base, size, end) || !host_range_end(host, size, host_begin, host_end) ||
        count_ >= kMaxRegions) {
        return false;
    }

    for (size_t i = 0; i < count_; ++i) {
        const Region &region = regions_[i];
        const uint64_t other_end = static_cast<uint64_t>(region.base) + region.size;
        const bool guest_overlap = static_cast<uint64_t>(base) < other_end &&
                                   static_cast<uint64_t>(region.base) < end;
        if (guest_overlap) {
            return false;
        }
    }

    regions_[count_++] = {base, static_cast<uint8_t *>(host), size, writable};
    return true;
}

bool AddressSpace::unmap(Address base, void *host) noexcept {
    for (size_t i = 0; i < count_; ++i) {
        if (regions_[i].base == base && regions_[i].host == host) {
            for (size_t j = i + 1; j < count_; ++j) {
                regions_[j - 1] = regions_[j];
            }
            --count_;
            regions_[count_] = {};
            return true;
        }
    }
    return false;
}

void *AddressSpace::resolve_bytes(Address address, size_t size, Access access) noexcept {
    return const_cast<void *>(static_cast<const AddressSpace *>(this)->resolve_bytes(address, size, access));
}

const void *AddressSpace::resolve_bytes(Address address, size_t size, Access access) const noexcept {
    if (size == 0) {
        return nullptr;
    }

    const uint64_t span = static_cast<uint64_t>(size);
    if (span > kAddressLimit - static_cast<uint64_t>(address)) {
        return nullptr;
    }
    const uint64_t end = static_cast<uint64_t>(address) + span;

    for (size_t i = 0; i < count_; ++i) {
        const Region &region = regions_[i];
        const uint64_t region_end = static_cast<uint64_t>(region.base) + region.size;
        if (address < region.base || end > region_end) {
            continue;
        }
        if (access == Access::Write && !region.writable) {
            return nullptr;
        }
        const size_t offset = static_cast<size_t>(address - region.base);
        return region.host + offset;
    }
    return nullptr;
}

bool AddressSpace::encode(const void *host, Address &address, size_t size) const noexcept {
    uintptr_t begin = 0, end = 0;
    if (!host_range_end(host, size, begin, end)) {
        return false;
    }

    for (size_t i = 0; i < count_; ++i) {
        const Region &region = regions_[i];
        const uintptr_t region_begin = reinterpret_cast<uintptr_t>(region.host);
        const uintptr_t region_end = region_begin + region.size;
        if (begin >= region_begin && end <= region_end) {
            const uint64_t guest_address = static_cast<uint64_t>(region.base) + (begin - region_begin);
            if (guest_address >= kAddressLimit) {
                return false;
            }
            address = static_cast<Address>(guest_address);
            return true;
        }
    }
    return false;
}

bool self_test() noexcept {
    alignas(16) uint8_t writable[64]{};
    alignas(16) uint8_t read_only[32]{};
    AddressSpace space;

    if (!space.map(0x02001000u, writable, sizeof writable, true)) return false;
    if (!space.map(0x02002000u, read_only, sizeof read_only, false)) return false;
    if (space.region_count() != 2) return false;

    uint32_t *word = resolve<uint32_t>(space, 0x02001004u, 1, Access::Write);
    if (!word) return false;
    *word = 0x12345678u;
    if (writable[4] != 0x78 || writable[7] != 0x12) return false;

    const AddressSpace &read_view = space;
    const uint32_t *read_word = resolve<uint32_t>(read_view, 0x02001004u);
    if (!read_word || *read_word != 0x12345678u) return false;
    if (resolve<uint32_t>(space, 0x02002000u, 1, Access::Write)) return false;
    Address encoded = 0xffffffffu;
    if (!space.encode(writable + 4, encoded, sizeof(uint32_t)) || encoded != 0x02001004u) return false;
    if (space.resolve_bytes(0x0200103fu, 2)) return false;
    if (space.resolve_bytes(0xfffffff0u, 32)) return false;
    if (space.resolve_bytes(0, 1)) return false;
    if (space.map(0x02001020u, read_only, 8, true)) return false;
    if (space.map(0xfffffff0u, read_only, 32, true)) return false;
    if (space.unmap(0x02002000u, read_only) == false) return false;
    if (space.resolve_bytes(0x02002000u, 1)) return false;

    alignas(16) uint8_t low_memory[16]{};
    if (!space.map(0x00000000u, low_memory, sizeof low_memory, true)) return false;
    if (space.resolve_bytes(0, 1) != low_memory) return false;
    encoded = 0xffffffffu;
    if (!space.encode(low_memory, encoded) || encoded != 0) return false;
    if (!space.unmap(0x00000000u, low_memory)) return false;
    if (space.resolve_bytes(0, 1)) return false;

    space.clear();
    return space.region_count() == 0;
}

} // namespace vd::guest
