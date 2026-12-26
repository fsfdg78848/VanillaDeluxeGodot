# Android ARM64 guest-address-space work

## Phase 4 scope

This phase establishes a checked mapping primitive for the original game's 32-bit numeric addresses. It does **not** change the original game build target or claim that the game core runs on ARM64.

### Added files

- `android_native/guest_address_space.h/.cpp`: fixed-capacity region table mapping 32-bit guest addresses to native-width host pointers.
- `android_native/tests/guest_address_space_tests.cpp`: deterministic tests for translations, reverse translations, bounds, overlap rejection, read-only mappings, unmapping, and 32-bit address overflow.
- `tools/audit_guest_address_assumptions.py`: inventories the existing game's x86/32-bit assumptions and prints a heuristic scan of likely pointer/integer casts.
- The Android GDExtension diagnostic bridge links the mapper and reports whether its self-test passes.

### Mapping contract

1. Guest addresses are always explicit `uint32_t` values.
2. Host pointers stay native-width; no pointer is narrowed to a 32-bit integer.
3. Each mapped guest region has non-empty caller-owned host storage and is fully contained in the 32-bit address range. Guest base address zero is allowed only when explicitly mapped (the DS low-memory window can use it).
4. Guest ranges cannot overlap.
5. Translations must fit entirely inside one region.
6. Write translations are rejected for read-only regions.
7. Reverse mapping returns a separate success flag so guest address zero is not confused with failure.
8. Typed translations check host alignment and multiplication overflow.
9. Region memory remains owned by the caller; the address-space table does not allocate or free it.

### CI validation

The build job compiles and runs the host tests with warnings treated as errors, links the same implementation into the Linux editor bridge and Android ARM64 bridge, and runs the architecture inventory script. This verifies the mapper's portable implementation and Android compilation, not integration with every original-game pointer.

## Why this is only a foundation

The current game source still targets `i686-pc-cygwin`. The existing hardware header converts unmapped DS numeric addresses directly into pointers, the original game structs were laid out for 32-bit pointers, the x86 host fiber implementation stores stack and function addresses in 32-bit words, and the rewind system relies on Windows memory protection and exception handling.

The new mapper is currently a standalone, tested primitive. The original game code does not yet use it. Porting the core requires a systematic migration of pointer-bearing game structures, fixed-address memory, overlay loading, callbacks/function pointers, and state serialization. It also requires replacing the x86 assembly and Windows-only services.

## Next gate

Before integrating the mapper into `core/hw/hw.h` or game code, establish a verified address map for the ROM image, main RAM, shared WRAM, low memory, hardware register blocks, VRAM/OAM/palette memory, and overlay regions. Then add ABI layout tests for representative original structs and prove they match the DS/32-bit layout. Do not alter original game layouts by trial and error.
