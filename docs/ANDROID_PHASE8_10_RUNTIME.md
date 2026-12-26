# Android Phases 8-10 runtime foundations

This document describes the isolated native runtime APIs added on top of the Phase 7 diagnostic bridge.

## Phase 8 — host fibers

Files: `host_fiber_runtime.h/.cpp`, `host_fiber_context.S`.

The 192-byte native context uses architecture-specific callee-saved state. Android ARM64 saves SP, x19-x30, d8-d15, FPCR, and FPSR. The Linux x86-64 backend exists to execute the same lifecycle tests in CI. Stacks are allocated with a no-access guard page.

The test creates one fiber, yields to the host twice, completes on the third resume, and then releases its stack.

This backend is intentionally not plugged into the legacy game scheduler. Guest `OSThread32` addresses and entry points require a dispatcher/translation layer; reinterpreting guest values as host pointers would be incorrect.

## Phase 9 — portable state memory blocks

Files: `portable_state_snapshot.h/.cpp`.

The `VDS2` v1 layout is:
- 20-byte header: magic, version, region count, total size, checksum.
- 20-byte directory entry per region: numeric ID, guest base, byte length, payload offset, region checksum.
- Concatenated region payload bytes.

All integers in the serialized format are little-endian. Validation checks the entire image and the requested target-region set before restore begins. The format contains no host addresses.

This API snapshots only buffers explicitly supplied by its caller; it is not the game's complete rewind/save-state implementation.

## Phase 10 — device-facing runtime contracts

Files: `android_runtime_adapter.h/.cpp`.

The input adapter maps DS button bits according to the existing `services_frame(pad, x, y)` contract. Touch is bounded to 256x192. App suspension produces a neutral input frame and clears held state. The PCM ring is bounded and SPSC; it does not allocate in push/pop.

The adapter is not yet bound to Godot's event callbacks, Android's audio callback, or the old core's `services_frame()`.

## Build/test contract

`android_native/build.py --all` now:
1. runs the existing guest address-space / DS layout / bindings tests;
2. runs the i686 and ARM64 guest ABI syntax probes;
3. executes the Phase 8-10 runtime tests on Linux x86-64;
4. compiles the ARM64 GDExtension, including the AArch64 context-switch assembly.

The build still exports the Godot prototype APK. It does not compile or link the original `i686-pc-cygwin` game core.

## Phase 11 — Godot device bridge

The Android GDExtension now exposes input/lifecycle and PCM queue methods on NsmbAndroidBridge. The AndroidRuntime autoload forwards the current Godot InputMap state to DS button bits each frame, translates lower-screen stylus touches into 256x192 DS coordinates, and clears input when the application loses focus. It can poll the latest native input frame.

The PCM queue is also exposed as PCM16LE input and stereo PackedVector2Array output for a later AudioStreamGenerator pump. It remains empty until the original core produces samples.

The DS frame is not yet consumed by the original core's services_frame(), and there is no audio producer/output pump. See ANDROID_PORT_STATUS.md for the precise readiness boundary.