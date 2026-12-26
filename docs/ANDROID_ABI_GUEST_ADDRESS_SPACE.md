# Android ARM64 guest-address-space work

## Phase 4 scope

This phase establishes a checked mapping primitive for the original game's 32-bit numeric addresses. It does **not** change the original game build target or claim that the game core runs on ARM64.

### Added files

- android_native/guest_address_space.h/.cpp: fixed-capacity region table mapping 32-bit guest addresses to native-width host pointers.
- android_native/tests/guest_address_space_tests.cpp: deterministic tests for translations, reverse translations, bounds, overlap rejection, read-only mappings, unmapping, and 32-bit address overflow.
- tools/audit_guest_address_assumptions.py: inventories the existing game's x86/32-bit assumptions and prints a heuristic scan of likely pointer/integer casts.
- The Android GDExtension diagnostic bridge links the mapper and reports whether its self-test passes.

### Mapping contract

1. Guest addresses are explicit uint32_t values.
2. Host pointers stay native-width; no pointer is narrowed to a 32-bit integer.
3. Each mapped guest region has non-empty caller-owned host storage and is fully contained in the 32-bit address range. Guest base address zero is allowed only when explicitly mapped.
4. Guest ranges cannot overlap.
5. Translations must fit entirely inside one guest region.
6. Write translations are rejected for read-only regions.
7. Reverse mapping returns a separate success flag so guest address zero is not confused with failure.
8. Typed translations check host alignment and multiplication overflow.
9. Region memory remains owned by the caller; the table does not allocate or free it.

## Phase 5 extension: low-memory mirrors and DS region catalog

The mapper now supports an explicit mirrored guest window. A mirror maps a guest span onto a smaller repeating backing store. The mapping must contain an integer number of mirror periods, and each returned pointer span must stay within one period. Reverse mapping is unavailable for a mirror because one host address represents multiple guest addresses.

A separate source-backed catalog records the currently verified DS guest windows:

- Low memory: guest 0x00000000..0x02000000, repeating every 0x8000 bytes; current host array is hw_low_memory[0x8040], while the source's fault-handler mask uses only the first 0x8000.
- Main arena: guest 0x021901e0..0x023e0000, size 0x24fe20; host storage is hw_main_arena[0x2afe20], leaving 0x60000 host-only extension bytes.
- Shared work: 0x027ff000..0x02800000, 0x1000 bytes.
- IO: 0x04000000..0x04002000, 0x2000 bytes.
- Palette: 0x05000000..0x05000800, 0x800 bytes.
- VRAM: 0x06000000..0x068a4000, 0x8a4000 bytes.
- OAM: 0x07000000..0x07000800, 0x800 bytes.

These are the extents declared by the current project sources. In particular, the catalog does not expand VRAM to the entire 0x06xxxxxx top-byte window simply because the old hw_ptr switch uses the high byte; the allocated array is only 0x8a4000 bytes.

## Why ROM and overlay data are not in this flat catalog

hw_rom is a pointer to the supplied ROM file, and hw_rom_read uses file offsets. Those offsets are not automatically guest RAM addresses. sys_romdata.cpp has a RomData table with individually addressed resource blocks loaded from the main program image or one of the ROM overlay images into separate named global arrays. It also supports a VDX1 extra-data path. sys_overlay.cpp restores overlay .data and .bss groups using native linker-provided ranges. These are not one stable contiguous host allocation, so Phase 5 does not fabricate a flat mapping for them.

## Validation and limitations

CI builds and runs:
- Normal guest mappings, access controls, overflow and alignment checks.
- A 32MB low-memory alias window backed by one 32KB period.
- Rejection of requests crossing the mirror boundary and reverse-map attempts on aliases.
- Sorted, non-overlapping DS region descriptors and exact edge-address checks.

The new model is still standalone. It is not wired into core/hw/hw.h, hw_ptr, sys_boot.cpp, sys_romdata.cpp, or sys_overlay.cpp. No game-core execution is claimed.

The next integration work must map live backing buffers, identify the addressable program/static-data ranges and overlay lifetimes, and then add 32-bit guest-layout checks for pointer-bearing structures. Only after that can the original game source begin replacing raw DS pointer casts.
