# Android Phase 6: DS memory bindings and game ABI probes

## DS memory binding API

Phase 5 recorded the DS address ranges. Phase 6 adds `android_native/ds_memory_bindings.h/.cpp`, which binds those descriptors to caller-owned host buffers.

The caller supplies seven backings in catalog order:

1. `hw_low_memory`: at least 0x8040 allocated bytes; only the first 0x8000 bytes form the repeated guest backing period.
2. `hw_main_arena`: at least 0x2afe20 allocated bytes; only the guest-visible 0x24fe20-byte interval is addressable.
3. `hw_shared`: 0x1000 bytes.
4. `hw_io`: 0x2000 bytes.
5. `hw_pal`: 0x800 bytes.
6. `hw_vram`: 0x8a4000 bytes.
7. `hw_oam`: 0x800 bytes.

A bind succeeds only when every pointer is non-null and every allocation satisfies the source-backed minimum size. A temporary mapping is validated first and committed only after all seven mappings succeed; failed rebinding leaves the previous address space intact. The binding object never owns or frees the supplied buffers.

The low-memory window maps 0x00000000..0x02000000 onto the first 0x8000-byte period. Requests that cross a mirror period are rejected rather than returning a pointer that falsely appears contiguous. The main arena's host-only extra 0x60000 bytes remain outside the guest-visible mapping.

## Fixed-width guest pointers

`android_native/guest_ptr32.h` introduces `GuestPtr32<T>` and `GuestSpan32<T>`. These store a 32-bit guest address (and, for a span, a 32-bit element count) rather than storing a host pointer in a serialized/game-layout field. Resolution must go through the checked guest address space.

This is a migration primitive only. Existing original game structures still contain raw C/C++ pointers and have not been mechanically rewritten to use these wrappers.

## ABI proof using the original SDK thread structures

The probes include the real checked-in `core/game/libs/autoload_2/include/thread_scheduler_2.h` definitions rather than a hand-written substitute.

The i686 compile probe verifies the original layout:
- `sizeof(OSThreadQueue) == 0x08`
- `sizeof(OSMutex) == 0x18`
- `sizeof(OSThread) == 0xc0`
- Key `OSThread` offsets include `mSp=0x38`, `mLr=0x3c`, `mPcPlus4=0x40`, `mSpSvc=0x44`, `mState=0x64`, and `mDestructor=0xb4`
- `sizeof(OSThreadInfo) == 0x10`

The Android ARM64 compile probe verifies the host-native pointer layout separately. It requires an 8-byte `OSThreadQueue`, a shifted function-pointer field, and an `OSThread` larger than the original 0xc0-byte structure. This is an expected incompatibility signal, not a build failure: it prevents the original 32-bit thread structure from being silently assumed safe on ARM64.

## What CI proves

- Host tests exercise all seven DS bindings with separately allocated stand-in buffers.
- Tests cover mirror aliasing, guest-visible main arena limits, exact end addresses, undersized/missing buffers, and transactional rebind.
- A `GuestPtr32` resolves through the mapped guest address space and retains a four-byte storage representation.
- Clang cross-compiles the original SDK thread structure against the 32-bit reference ABI.
- The Android NDK cross-compiles the same source structure against ARM64 and verifies the expected native-width layout difference.
- Both Linux editor and Android ARM64 bridge link the new binding implementation.

## Explicit boundary

The diagnostic bridge does not link `core/platform/sys_memory.cpp` or `sys_boot.cpp`; therefore the seven test buffers are not the live `hw_*` game buffers. The bridge reports `live_game_memory_bound=false`. No game-core boot, level execution, audio, or frame rendering is claimed.

Next work must replace the original game's raw 32-bit pointer use with guest-address resolution, wire the binding object to the live core arrays once those sources are ported, and address the OS thread/fiber and Windows virtual-memory dependencies. ROM file offsets and overlay lifetime/address ranges still need their own mapping model.
