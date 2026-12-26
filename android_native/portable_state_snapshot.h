#pragma once

#include <cstddef>
#include <cstdint>

namespace vd::state {

constexpr size_t kMaxSnapshotRegions = 32;

struct RegionView {
    uint32_t id;
    uint32_t guest_base;
    const void *data;
    size_t size;
};

struct MutableRegionView {
    uint32_t id;
    uint32_t guest_base;
    void *data;
    size_t size;
};

// The format stores guest IDs/addresses and bytes only. No host pointers,
// stack addresses, function pointers, or allocator metadata are serialized.
bool measure(const RegionView *regions, size_t count, size_t &required) noexcept;
bool save(const RegionView *regions, size_t count, void *output,
          size_t capacity, size_t &written) noexcept;
bool validate(const void *snapshot, size_t size,
              const MutableRegionView *regions, size_t count) noexcept;
bool restore(const void *snapshot, size_t size,
             const MutableRegionView *regions, size_t count) noexcept;

bool snapshot_self_test() noexcept;

} // namespace vd::state
