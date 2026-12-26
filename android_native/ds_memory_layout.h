#pragma once

#include <cstddef>
#include <cstdint>

namespace vd::ds {

using Address = uint32_t;

// Source-backed inventory of DS-addressable windows represented by the PC core.
struct Region {
    const char *name;
    Address guest_base;
    uint32_t guest_span;
    uint32_t host_visible_size;
    uint32_t host_allocation_size;
    uint32_t mirror_period;
    bool writable;
    const char *source_note;
};

const Region *regions(size_t &count) noexcept;
size_t region_count() noexcept;
const Region *find_region(Address address) noexcept;
bool translate_offset(const Region &region, Address address, size_t size,
                      size_t &host_offset) noexcept;
bool validate_layout() noexcept;
bool self_test() noexcept;

} // namespace vd::ds
