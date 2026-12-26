# Android Phase 7: fixed-width guest thread ABI

## Goal

The original NSMB DS SDK scheduler structures contain native C pointers and function pointers. On i686 those fields are four bytes; on Android ARM64 they are eight bytes. Reusing the original structures directly on ARM64 shifts later fields and breaks the DS guest-memory layout.

Phase 7 adds a separate, fixed-width guest-memory mirror. It does not alter the original game SDK headers or claim that the scheduler is running on Android.

## New mirror

`android_native/guest_thread_abi32.h` defines:
- `GuestDataPtr32<T>`: a four-byte numeric guest data address.
- `GuestCodePtr32`: a four-byte guest code address, kept distinct from data pointers.
- `OSThreadQueue32`, `OSMutexQueue32`, `OSMutex32`, `OSThread32`, and `OSThreadInfo32`.

The `OSThread32` layout is exactly 0xc0 bytes and preserves the SDK offsets: SP 0x38, LR 0x3c, PC+4 0x40, supervisor SP 0x44, state 0x64, next thread 0x68, queue 0x78, mutex queue 0x88, join queue 0x9c, and destructor address 0xb4.

The mirror is deliberately freestanding: it uses the project's fixed-width scalar aliases and compiler layout assertions, so the i686 cross-target probe does not accidentally depend on the host C++ standard-library sysroot.

## CI verification

Both ABI probes include the real SDK definition from `core/game/libs/autoload_2/include/thread_scheduler_2.h` and the new mirror:
- i686 verifies `sizeof(OSThread32) == sizeof(OSThread) == 0xc0` and compares the critical offsets.
- Android ARM64 verifies the guest mirror remains 0xc0 bytes while the native SDK `OSThread` is larger and uses shifted native pointer fields.
- Host runtime tests verify the mirror sizes and the guest address-zero behavior: address zero is a conventional null encoding in some fields, but the DS low-memory mapping can also resolve numeric address zero when explicitly mapped.
- The ARM64 diagnostic bridge reports the mirror size and explicitly reports `native_scheduler_migrated=false`.

## Important distinction

The mirror describes guest bytes only. It is not safe to cast it to the native `OSThread` struct and it does not implement scheduling, context switching, callback dispatch, stack allocation, or thread wakeups. Guest code addresses remain numeric values; a separate executable-code dispatch mechanism is still needed.

The actual `core/platform/host_fiber.cpp` remains Windows/x86-specific: it uses naked x86 assembly, the Windows FS/TIB state, and VirtualAlloc/VirtualFree. Android ARM64 fiber switching and state capture are not implemented. The original scheduler sources still use native pointer-bearing SDK structs.

## Next migration boundary

1. Define an ARM64 host scheduler object that is separate from `OSThread32`.
2. Translate guest thread IDs, stack addresses, links, and code addresses through explicit mapping/dispatch APIs.
3. Implement and test the Android stack/context-switch backend without changing guest structure sizes.
4. Replace the Windows-only stack snapshot/state code with an explicit, portable save-state format.
5. Only then migrate SDK scheduler entry points and test real game threads.

No game-core execution is claimed in this phase.
