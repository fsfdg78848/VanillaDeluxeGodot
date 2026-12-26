# DS memory layout inventory for the Android ARM64 port

## Scope

This inventory is derived from the checked-in core/ sources. It describes guest-address intervals and host backing sizes already declared by this project. It does not assert that these regions have been connected to the Android runtime.

## Verified region table

All intervals are half-open: the start is included and the end is excluded.

| Region | Guest interval | Guest span | Host-visible backing | Host allocation |
|---|---:|---:|---:|---:|
| Low-memory mirror | 0x00000000..0x02000000 | 0x02000000 | 0x8000 repeating | 0x8040 |
| Main-memory arena | 0x021901e0..0x023e0000 | 0x24fe20 | 0x24fe20 | 0x2afe20 |
| Shared work | 0x027ff000..0x02800000 | 0x1000 | 0x1000 | 0x1000 |
| IO registers | 0x04000000..0x04002000 | 0x2000 | 0x2000 | 0x2000 |
| Palette | 0x05000000..0x05000800 | 0x800 | 0x800 | 0x800 |
| VRAM | 0x06000000..0x068a4000 | 0x8a4000 | 0x8a4000 | 0x8a4000 |
| OAM | 0x07000000..0x07000800 | 0x800 | 0x800 | 0x800 |

## Source interpretation

### Low memory

core/platform/platform.h declares hw_low_memory[0x8040]. core/platform/host_win.cpp documents that the first 32MB of the DS address space expose the same 32KB of fast memory repeatedly. Its fault handler checks addresses below 0x02000000 and translates each by address & 0x7fff. core/platform/sys_boot.cpp clears the array and loads at most 0x8000 bytes from the program's first fast-memory block.

The address-space mapper therefore represents this as a 0x02000000 guest span with a 0x8000 mirror period. The extra 0x40 bytes in the host allocation are not part of the mirror period. A single returned pointer cannot describe a read/write that wraps over the end of the 32KB period, so the new mapper rejects such spans.

### Main-memory arena

core/platform/sys_boot.cpp documents the DS free-main-memory interval as 0x021901e0 to 0x023e0000. That interval is 0x24fe20 bytes. The same source allocates hw_main_arena[0x2afe20], exactly 0x60000 bytes more. The catalog maps only the source-commented DS interval; it leaves the additional host capacity unexposed as guest addresses.

### Hardware-backed windows

core/hw/hw.h declares the exact arrays used by the existing hw_ptr helper: IO 0x2000, palette 0x800, VRAM 0x8a4000, OAM 0x800, and shared memory 0x1000 at 0x027ff000. The catalog uses those declared array extents. In particular, it does not assume every address with top byte 0x06 is inside the allocated VRAM array.

## ROM image and overlays

The ROM file itself is held through hw_rom and accessed using byte offsets in hw_rom_read. sys_boot.cpp reads the program image using ROM-header fields, unpacks it, and passes it to romdata_load.

sys_romdata.cpp defines individual RomData records: each has a host destination array, capacity, source size, overlay number, and DS address used to locate the source bytes. Some blocks come from the main program image; others are read from overlay images selected through the ROM overlay table. Its VDX1 path can instead supply separate extra-data entries.

sys_overlay.cpp keeps initial copies of native linker-provided overlay .data ranges, restores .bss, and reruns constructors/destructors. It does not expose one permanent contiguous guest backing array. Therefore the ROM file and current overlay arrays are intentionally not listed as flat guest regions in this phase.

## Runtime integration still outstanding

The descriptors and tests are compiled into the Linux and Android bridge, but they are not yet connected to live buffers or to hw_ptr. The old hw_ptr remains unchanged. The next step is to create explicit per-buffer bindings, define how overlay replacement updates address mappings, and check 32-bit layouts for the original pointer-bearing game structures before any native-core execution is attempted.
