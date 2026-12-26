#include "ds_memory_layout.h"

namespace vd::ds {
namespace {

constexpr uint64_t kAddressLimit = uint64_t{1} << 32;

constexpr Region kRegions[] = {
    {
        "low-memory-mirror",
        0x00000000u,
        0x02000000u,
        0x00008000u,
        0x00008040u,
        0x00008000u,
        true,
        "hw_low_memory[0x8040]; host_win.cpp masks addresses with 0x7fff and documents 32MB of 32KB mirrors"
    },
    {
        "main-memory-arena",
        0x021901e0u,
        0x0024fe20u,
        0x0024fe20u,
        0x002afe20u,
        0,
        true,
        "sys_boot.cpp: DS free memory 0x021901e0..0x023e0000; host arena adds 0x60000 bytes"
    },
    {
        "shared-work",
        0x027ff000u,
        0x00001000u,
        0x00001000u,
        0x00001000u,
        0,
        true,
        "hw.h: hw_shared[0x1000] at 0x027ff000"
    },
    {
        "io-registers",
        0x04000000u,
        0x00002000u,
        0x00002000u,
        0x00002000u,
        0,
        true,
        "hw.h: hw_io[0x2000]"
    },
    {
        "palette-memory",
        0x05000000u,
        0x00000800u,
        0x00000800u,
        0x00000800u,
        0,
        true,
        "hw.h: hw_pal[0x800]"
    },
    {
        "vram",
        0x06000000u,
        0x008a4000u,
        0x008a4000u,
        0x008a4000u,
        0,
        true,
        "hw.h: hw_vram[0x8a4000]; catalog uses allocated extent, not the whole 0x06xxxxxx byte window"
    },
    {
        "oam",
        0x07000000u,
        0x00000800u,
        0x00000800u,
        0x00000800u,
        0,
        true,
        "hw.h: hw_oam[0x800]"
    },
};

} // namespace

const Region *regions(size_t &count) noexcept {
    count = sizeof(kRegions) / sizeof(kRegions[0]);
    return kRegions;
}

size_t region_count() noexcept {
    return sizeof(kRegions) / sizeof(kRegions[0]);
}

const Region *find_region(Address address) noexcept {
    for (const Region &region : kRegions) {
        if (address >= region.guest_base &&
            static_cast<uint64_t>(address) <
                static_cast<uint64_t>(region.guest_base) + region.guest_span) {
            return &region;
        }
    }
    return nullptr;
}

bool translate_offset(const Region &region, Address address, size_t size,
                      size_t &host_offset) noexcept {
    if (size == 0 || address < region.guest_base) {
        return false;
    }
    const uint64_t delta = static_cast<uint64_t>(address) - region.guest_base;
    if (delta >= region.guest_span || static_cast<uint64_t>(size) > region.guest_span - delta) {
        return false;
    }

    size_t offset = static_cast<size_t>(delta);
    if (region.mirror_period != 0) {
        offset %= region.mirror_period;
    }
    if (offset > region.host_visible_size ||
        size > static_cast<size_t>(region.host_visible_size) - offset) {
        return false;
    }
    host_offset = offset;
    return true;
}

bool validate_layout() noexcept {
    const size_t count = region_count();
    for (size_t i = 0; i < count; ++i) {
        const Region &region = kRegions[i];
        const uint64_t end = static_cast<uint64_t>(region.guest_base) + region.guest_span;
        if (region.guest_span == 0 || end > kAddressLimit ||
            region.host_visible_size == 0 ||
            region.host_allocation_size < region.host_visible_size) {
            return false;
        }

        if (region.mirror_period != 0) {
            if (region.mirror_period != region.host_visible_size ||
                region.guest_span % region.mirror_period != 0) {
                return false;
            }
        } else if (region.guest_span != region.host_visible_size) {
            return false;
        }

        if (i != 0) {
            const Region &previous = kRegions[i - 1];
            const uint64_t previous_end =
                static_cast<uint64_t>(previous.guest_base) + previous.guest_span;
            if (region.guest_base < previous_end) {
                return false;
            }
        }
    }
    return true;
}

bool self_test() noexcept {
    if (!validate_layout() || region_count() != 7) {
        return false;
    }

    const Region *low = find_region(0x01ffffffu);
    if (!low || low->mirror_period != 0x8000u ||
        low->guest_span != 0x02000000u ||
        low->host_allocation_size != 0x8040u) {
        return false;
    }

    size_t offset = 0xffffffffu;
    if (!translate_offset(*low, 0x00008003u, 1, offset) || offset != 3) return false;
    if (!translate_offset(*low, 0x01ffffffu, 1, offset) || offset != 0x7fff) return false;
    if (translate_offset(*low, 0x00007fffu, 2, offset)) return false;

    const Region *main = find_region(0x021901e0u);
    if (!main || main->guest_span != 0x24fe20u ||
        main->host_allocation_size != 0x2afe20u) {
        return false;
    }
    if (!translate_offset(*main, 0x023dffffu, 1, offset) || offset != 0x24fe1fu) return false;
    if (translate_offset(*main, 0x023dffffu, 2, offset)) return false;

    if (find_region(0x02000000u) != nullptr) return false;
    if (find_region(0x023e0000u) != nullptr) return false;
    if (!find_region(0x027ff000u) || !find_region(0x04001fffu) ||
        !find_region(0x050007ffu) || !find_region(0x068a3fffu) ||
        !find_region(0x070007ffu)) {
        return false;
    }
    if (find_region(0x068a4000u) != nullptr) return false;
    return true;
}

} // namespace vd::ds
