#include "portable_state_snapshot.h"

#include <cstring>
#include <limits>

namespace vd::state {

namespace {
constexpr uint32_t kMagic = 0x32534456u; // VDS2
constexpr uint32_t kVersion = 1;
constexpr size_t kHeaderBytes = 20;
constexpr size_t kEntryBytes = 20;

uint32_t read_u32(const uint8_t *p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

void write_u32(uint8_t *p, uint32_t value) noexcept {
    p[0] = static_cast<uint8_t>(value);
    p[1] = static_cast<uint8_t>(value >> 8);
    p[2] = static_cast<uint8_t>(value >> 16);
    p[3] = static_cast<uint8_t>(value >> 24);
}

uint32_t hash_bytes(const uint8_t *p, size_t size) noexcept {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; ++i) {
        hash ^= p[i];
        hash *= 16777619u;
    }
    return hash;
}

template <typename View>
bool regions_are_valid(const View *regions, size_t count, size_t &payload) noexcept {
    payload = 0;
    if (regions == nullptr || count == 0 || count > kMaxSnapshotRegions) {
        return false;
    }
    for (size_t i = 0; i < count; ++i) {
        const View &region = regions[i];
        if (region.data == nullptr || region.size == 0 ||
            region.size > std::numeric_limits<uint32_t>::max() ||
            payload > std::numeric_limits<size_t>::max() - region.size) {
            return false;
        }
        const uint64_t end = static_cast<uint64_t>(region.guest_base) + region.size;
        if (end > 0x100000000ull) {
            return false;
        }
        payload += region.size;
        for (size_t j = 0; j < i; ++j) {
            if (regions[j].id == region.id) {
                return false;
            }
            const uint64_t other_end = static_cast<uint64_t>(regions[j].guest_base) + regions[j].size;
            if (static_cast<uint64_t>(region.guest_base) < other_end &&
                static_cast<uint64_t>(regions[j].guest_base) < end) {
                return false;
            }
        }
    }
    return true;
}

const MutableRegionView *find_region(const MutableRegionView *regions, size_t count,
                                     uint32_t id) noexcept {
    for (size_t i = 0; i < count; ++i) {
        if (regions[i].id == id) {
            return &regions[i];
        }
    }
    return nullptr;
}
} // namespace

bool measure(const RegionView *regions, size_t count, size_t &required) noexcept {
    required = 0;
    size_t payload = 0;
    if (!regions_are_valid(regions, count, payload) ||
        count > (std::numeric_limits<size_t>::max() - kHeaderBytes) / kEntryBytes) {
        return false;
    }
    const size_t directory = count * kEntryBytes;
    if (payload > std::numeric_limits<size_t>::max() - kHeaderBytes - directory) {
        return false;
    }
    required = kHeaderBytes + directory + payload;
    return required <= std::numeric_limits<uint32_t>::max();
}

bool save(const RegionView *regions, size_t count, void *output,
          size_t capacity, size_t &written) noexcept {
    written = 0;
    size_t required = 0;
    if (output == nullptr || !measure(regions, count, required) || capacity < required) {
        return false;
    }

    uint8_t *bytes = static_cast<uint8_t *>(output);
    write_u32(bytes + 0, kMagic);
    write_u32(bytes + 4, kVersion);
    write_u32(bytes + 8, static_cast<uint32_t>(count));
    write_u32(bytes + 12, static_cast<uint32_t>(required));
    write_u32(bytes + 16, 0);

    size_t cursor = kHeaderBytes + count * kEntryBytes;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *entry = bytes + kHeaderBytes + i * kEntryBytes;
        write_u32(entry + 0, regions[i].id);
        write_u32(entry + 4, regions[i].guest_base);
        write_u32(entry + 8, static_cast<uint32_t>(regions[i].size));
        write_u32(entry + 12, static_cast<uint32_t>(cursor));
        write_u32(entry + 16, hash_bytes(static_cast<const uint8_t *>(regions[i].data), regions[i].size));
        std::memcpy(bytes + cursor, regions[i].data, regions[i].size);
        cursor += regions[i].size;
    }
    write_u32(bytes + 16, hash_bytes(bytes + kHeaderBytes, required - kHeaderBytes));
    written = required;
    return true;
}

bool validate(const void *snapshot, size_t size,
              const MutableRegionView *regions, size_t count) noexcept {
    if (snapshot == nullptr || size < kHeaderBytes || regions == nullptr ||
        count == 0 || count > kMaxSnapshotRegions) {
        return false;
    }
    const uint8_t *bytes = static_cast<const uint8_t *>(snapshot);
    if (read_u32(bytes + 0) != kMagic || read_u32(bytes + 4) != kVersion ||
        read_u32(bytes + 8) != count || read_u32(bytes + 12) != size ||
        hash_bytes(bytes + kHeaderBytes, size - kHeaderBytes) != read_u32(bytes + 16)) {
        return false;
    }

    size_t target_payload = 0;
    if (!regions_are_valid(regions, count, target_payload)) {
        return false;
    }
    size_t cursor = kHeaderBytes + count * kEntryBytes;
    if (cursor > size) {
        return false;
    }
    uint32_t seen[kMaxSnapshotRegions]{};
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *entry = bytes + kHeaderBytes + i * kEntryBytes;
        const uint32_t id = read_u32(entry + 0);
        const uint32_t base = read_u32(entry + 4);
        const uint32_t region_size = read_u32(entry + 8);
        const uint32_t offset = read_u32(entry + 12);
        const uint32_t checksum = read_u32(entry + 16);
        if (offset != cursor || region_size == 0 ||
            static_cast<uint64_t>(cursor) + region_size > size) {
            return false;
        }
        for (size_t j = 0; j < i; ++j) {
            if (seen[j] == id) {
                return false;
            }
        }
        seen[i] = id;
        const MutableRegionView *target = find_region(regions, count, id);
        if (target == nullptr || target->guest_base != base || target->size != region_size ||
            hash_bytes(bytes + cursor, region_size) != checksum) {
            return false;
        }
        cursor += region_size;
    }
    return cursor == size && target_payload == size - kHeaderBytes - count * kEntryBytes;
}

bool restore(const void *snapshot, size_t size,
             const MutableRegionView *regions, size_t count) noexcept {
    if (!validate(snapshot, size, regions, count)) {
        return false;
    }
    const uint8_t *bytes = static_cast<const uint8_t *>(snapshot);
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *entry = bytes + kHeaderBytes + i * kEntryBytes;
        const uint32_t id = read_u32(entry + 0);
        const size_t region_size = read_u32(entry + 8);
        const size_t offset = read_u32(entry + 12);
        const MutableRegionView *target = find_region(regions, count, id);
        std::memcpy(target->data, bytes + offset, region_size);
    }
    return true;
}

bool snapshot_self_test() noexcept {
    uint8_t first[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    uint8_t second[5] = {9, 10, 11, 12, 13};
    const RegionView source[] = {
        {1, 0x02000000u, first, sizeof(first)},
        {2, 0x027ff000u, second, sizeof(second)},
    };
    size_t required = 0;
    if (!measure(source, 2, required)) {
        return false;
    }
    uint8_t encoded[128]{};
    size_t written = 0;
    if (!save(source, 2, encoded, sizeof(encoded), written) || written != required) {
        return false;
    }

    uint8_t restored_first[8]{};
    uint8_t restored_second[5]{};
    const MutableRegionView target[] = {
        {2, 0x027ff000u, restored_second, sizeof(restored_second)},
        {1, 0x02000000u, restored_first, sizeof(restored_first)},
    };
    if (!validate(encoded, written, target, 2) || !restore(encoded, written, target, 2) ||
        std::memcmp(first, restored_first, sizeof(first)) != 0 ||
        std::memcmp(second, restored_second, sizeof(second)) != 0) {
        return false;
    }

    restored_first[0] = 0xee;
    encoded[written - 1] ^= 0x80;
    if (validate(encoded, written, target, 2)) {
        return false;
    }
    const uint8_t before = restored_first[0];
    if (restore(encoded, written, target, 2) || restored_first[0] != before) {
        return false;
    }

    const RegionView overlap[] = {
        {1, 0x1000u, first, sizeof(first)},
        {2, 0x1004u, second, sizeof(second)},
    };
    return !measure(overlap, 2, required);
}

} // namespace vd::state
