# Android port status

## Phase 1: Godot Android export (prototype only)

This phase adds an ARM64 Android export path for the project that is currently selected by the project.godot file.

The current startup scene is scenes/port/rom_loader.tscn. It uses the GDScript implementation under scripts/port/; after a ROM is loaded, its current play path enters the first-level prototype (scenes/port/world_1_1.tscn). The resulting APK is therefore an **Android packaging and device-smoke-test build of the Godot prototype**, not the complete eight-world PC release.

The prototype asks the player to select their own compatible game dump. No game ROM or extracted game data is added to this repository or to the build workflow.

## Why this is not yet the full PC port

The complete PC game is a separate native path:

- scripts/core/core_native.gd only loads nsmb_core.windows.x86_64.dll and explicitly rejects platforms other than Windows x86-64.
- It starts nsmb_core.exe as a separate process.
- core/build.py targets the 32-bit i686-pc-cygwin game ABI and uses Windows COFF/SDK linking.
- core/ext/build.py, core/ext/nsmb_core.cpp, and core/ext/link_win.cpp depend on Windows APIs, process creation, shared mappings, and Windows synchronization.

An Android export preset cannot make those binaries run on ARM64. The complete native core needs a separate Android architecture: an ARM64 GDExtension/native library, a replacement for the Windows process/IPC layer, and Android-compatible audio, input, threading, and file handling. The current phases deliberately do not pretend that this work is complete.

## Phase 1 build

- Export preset: **Android Prototype**
- ABI: **arm64-v8a**
- Renderer: the project's existing mobile Compatibility renderer setting
- CI: GitHub Actions exports a debug APK and uploads it as an artifact
- ROM handling: use the app's existing picker and local cache; the workflow never needs or receives a ROM

# Android native-core architecture audit

## Phase 3: ARM64 GDExtension bridge bring-up

This phase adds the first Android ARM64 native library to the project. It is a **bridge and ABI diagnostic probe**, not the original game core.

Files:

- android_native/android_bridge.cpp registers NsmbAndroidBridge with Godot and reports the native platform, pointer width, original game ABI, and remaining blockers.
- android_native/nsmb_android_bridge.gdextension selects a Linux x86-64 library for the Linux CI editor scan and an Android ARM64 library for the debug APK.
- android_native/build.py builds the Linux editor-load library and the Android ARM64 shared library with the NDK.
- tools/check_android_native_readiness.py guards the known architecture blockers so this probe cannot silently be mistaken for a working game core.

The extension uses Godot's android.debug.arm64 feature tags for the debug ARM64 library. The APK ABI directory remains arm64-v8a. See the [Godot 4.8 GDExtension file reference](https://docs.godotengine.org/en/4.8/engine_details/engine_api/gdextension/gdextension_file.html) for the platform and architecture tags.

## Why the full core is not linked yet

The existing build is more than a Windows wrapper around portable game code:

1. core/build.py compiles the original game sources with GAME_TARGET = i686-pc-cygwin. That is a 32-bit x86 game ABI, not ARM64.
2. core/ext/link_win.cpp uses Win32 process creation, shared file mappings, events, and process handles to launch and communicate with a separate game process.
3. core/platform/host_fiber.cpp switches game stacks with x86 naked assembly and stores stack/function/argument addresses in 32-bit fields.
4. core/platform/state.cpp relies on Windows page-protection changes, access-violation handlers, and SSE2 page copies to capture state.
5. The existing audio and controller backends include Windows-specific APIs (snd_out_win.cpp, usb_win.cpp).

A 64-bit Android GDExtension cannot load the existing 32-bit Windows executable or Windows DLL. Merely compiling replacements for link_win.cpp would not fix the game ABI, stack switching, memory/state model, or hardware backends.

## What Phase 3 proves

- The project can build a separate native GDExtension shared library for arm64-v8a with the configured Android NDK.
- Godot's Android export can package that library alongside the GDScript prototype.
- The native bridge can register a Godot class and return diagnostics through the GDExtension interface.
- CoreNative.why() can distinguish “bridge loaded, game core not ported” from “bridge failed to load”.

It does **not** prove that the original DS game C++ sources compile for ARM64, run on Android, or expose the original NsmbCore class.

## Phase 4: 32-bit guest address-space foundation

A checked address-space module maps explicit uint32_t guest addresses to native-width host pointers. It rejects overlapping or out-of-range guest regions, checks translation bounds and write permissions, supports reverse mapping, and verifies typed alignment. It also permits explicit address zero without confusing a null translation with an unmapped result.

CI compiles and runs deterministic host tests with warnings treated as errors, then links the same implementation into the Android ARM64 bridge. The mapper is deliberately **not yet wired into the original game sources**. The original hardware header still returns raw pointers for unmapped DS addresses, game structures retain the 32-bit pointer ABI, and host services remain Windows/x86-specific.

## Phase 5: source-backed DS memory layout

This phase adds a seven-window DS memory catalog derived from the checked-in core sources and extends the guest mapper to represent the low-memory mirror without truncating host pointers.

The catalog records:

- The first 32MB of guest addresses mirrored over the first 32KB of hw_low_memory. The source allocates 0x8040 bytes, but the fault handler masks with 0x7fff, so only 0x8000 bytes are in the mirror period.
- The DS free main-memory arena at 0x021901e0..0x023e0000 (0x24fe20 guest-visible bytes). The host allocation is 0x2afe20, which adds 0x60000 bytes not present in the source's DS free-memory interval.
- The exact declared shared-work, IO, palette, VRAM, and OAM backing extents from hw.h.

The mirrored mapper rejects a request that crosses a 32KB mirror boundary, because one contiguous host pointer cannot express a wrapped translation. Reverse mapping is disabled for mirrored regions, since a host pointer can correspond to many guest addresses. Tests cover these cases and the layout catalog's boundary addresses.

The catalog is an architecture model only. It does not yet bind the descriptors to live hw_* buffers or change hw_ptr. ROM file offsets are not DS guest addresses. The RomData table loads resources from main-image or overlay data into separate named host arrays, and overlay groups are restored through their own data/BSS ranges; those resources need explicit per-symbol or per-overlay mapping before they can be wired into the address space.

See [ANDROID_DS_MEMORY_LAYOUT.md](ANDROID_DS_MEMORY_LAYOUT.md) for the source references, exact intervals, and the remaining integration boundary.

## Remaining implementation milestones

1. Wire the new injectable DS memory bindings to the live hw_* buffers once the original core sources are ported; then resolve addressable program/static-data and overlay lifetimes.
2. Add ABI layout checks for representative pointer-bearing original game structures and migrate guest pointers away from raw 32-bit casts.
3. Replace the Windows x86 fiber switch, stack persistence, virtual-memory protection, and exception-driven state capture. Keep rewind/run-ahead disabled until a safe Android implementation exists.
4. Port ROM/file access, durable save files, audio output, controller input, and application lifecycle handling to Android.
5. Compile the actual game and hardware sources into the Android native library, add ROM boot/step/frame/audio methods, and test them against the existing GDScript prototype.
6. Only then enable the world map, all worlds, Deluxe graphics, multiplayer, and other native-core features.

Do not mark the full Android port ready until the bridge reports a real core implementation and device testing confirms it.

## Test checklist on a real Android device

1. Install the debug APK and confirm it starts without a missing-library error.
2. Open the native file picker and select a compatible user-provided ROM.
3. Confirm the local extraction/cache completes and survives an app restart.
4. Confirm the current first-level prototype opens and check audio, screen scaling, orientation, and touch input.
5. Record crashes and logcat output before beginning the Android native-core work.

Do not label the Phase 1 artifact as a full Android port until the native-core phases and device tests are complete.


## Phase 6: DS memory bindings and original game ABI probes

Phase 6 adds a checked binding API that accepts the seven caller-owned host buffers corresponding to the source-backed DS memory catalog. It validates each source allocation size, maps the low-memory mirror and DS-visible main arena, and commits new bindings only after all regions validate. Host CI tests use isolated stand-in buffers; the Android bridge reports `live_game_memory_bound=false` because the original `sys_memory.cpp` and `sys_boot.cpp` objects are not linked into the diagnostic extension.

The new `GuestPtr32<T>` and `GuestSpan32<T>` wrappers preserve 32-bit guest pointer fields and resolve them only through the checked address-space object.

ABI probes compile the real SDK `OSThread` definitions from `thread_scheduler_2.h` for both i686 and Android ARM64:
- The 32-bit reference layout is `OSThread=0xc0`, `OSThreadQueue=0x08`, and `OSThreadInfo=0x10`.
- The ARM64 native-pointer layout is intentionally verified as larger, with pointer offsets shifted. That mismatch is expected and confirms these original structures must be migrated before the native core can safely run on ARM64.

The build still does not compile or execute the complete native game. Win32 process/IPC, x86 fibers, Windows virtual-memory state capture, audio/input, ROM and overlay mapping, and the live game-core integration remain blockers. See [ANDROID_DS_MEMORY_BINDINGS_ABI.md](ANDROID_DS_MEMORY_BINDINGS_ABI.md) for the exact contracts and tests.


## Phase 7: fixed-width guest thread ABI mirror

Phase 7 adds `android_native/guest_thread_abi32.h`, a freestanding set of fixed-width guest scheduler structures based on the original SDK `thread_scheduler_2.h`. The guest `OSThread32` remains exactly 0xc0 bytes on both i686 and ARM64; its key pointer and callback fields remain four-byte numeric guest addresses. CI compares its offsets with the original SDK structure under i686 and separately confirms that the ARM64 native SDK structure has a different layout.

The diagnostic bridge now reports the guest thread mirror size and `native_scheduler_migrated=false`. The mirror is only a memory-layout representation: it is not a native scheduler, does not dispatch guest function addresses, and does not perform context switches.

The original `host_fiber.cpp` remains Windows/x86-specific (naked x86 assembly, Windows FS/TIB state, VirtualAlloc/VirtualFree). Android ARM64 stack switching, thread scheduling, and portable state snapshots remain future work. See [ANDROID_GUEST_THREAD_ABI32.md](ANDROID_GUEST_THREAD_ABI32.md).

### Remaining milestones

1. Add a distinct ARM64 host-thread object and guest-to-host link/stack/code-address translation.
2. Implement and test Android ARM64 context switching, wakeups, and thread teardown.
3. Replace Windows-only fiber snapshots and VirtualProtect/exception-based state capture.
4. Bind the guest address catalog to the real hardware/game arrays and map executable code, ROM images, and overlay lifetimes.
5. Port Android file/save, audio, input, and application lifecycle services, then compile and boot the actual game core.

## Phase 8: native-width host fiber runtime foundation

The Android-native bridge now contains a standalone host fiber runtime with a guarded stack and an architecture-specific context switch:
- Android ARM64 saves/restores SP, x19-x30, d8-d15, FPCR, and FPSR.
- Linux x86-64 provides the CI execution backend for the same context structure and fiber lifecycle.
- The context is native-width and separate from the fixed 0xc0-byte guest `OSThread32` mirror.

CI runs a three-resume/yield completion test on the Linux host and compiles the AArch64 assembly into the Android bridge.

**Integration boundary:** this is not wired into `core/platform/sys_irq.cpp`. The original SDK scheduler still uses pointer-bearing `OSThread` objects and the PC `host_fiber.cpp`; the full DS thread dispatcher, guest stack/address translation, thread wakeups, and state restore are not migrated. The bridge continues to report `native_scheduler_migrated=false`.

## Phase 9: pointer-free portable memory snapshot format

A versioned `VDS2` snapshot format now serializes caller-supplied guest-region IDs, DS guest base addresses, byte lengths, checksums, and region bytes in explicit little-endian fields. It does not serialize host pointers, function pointers, native stack addresses, or allocator metadata.

The reader validates the complete header, directory, region map, bounds, and checksums before it changes any destination bytes. CI tests round-trip restoration with reordered host buffers, reject overlapping guest ranges, and verify corrupt input does not partially modify memory.

**Integration boundary:** the snapshot API currently accepts explicit caller-owned region buffers. The live `hw_*` arrays, ROM/overlay lifetime, guest thread stacks, scheduler state, graphics/audio state modules, and the existing Windows page-protection rewind engine are not yet connected. This is a portable format foundation, not a replacement for the complete save-state system.

## Phase 10: Android input/audio/lifecycle adapter foundation

The runtime adapter defines the original DS pad-bit positions (A/B/Select/Start/d-pad/L/R/X/Y), touch coordinates in the DS 256x192 range, microphone strength buckets, and a resume/pause gate that clears held inputs when the app is suspended. A bounded single-producer/single-consumer PCM sample ring is included for a future native audio callback.

CI tests button-bit mapping, touch bounds, lifecycle input release, and audio queue wrap/full/empty behavior.

**Integration boundary:** the adapter is not yet connected to Godot input events, Android audio output, application lifecycle callbacks, or `services_frame()` in the original game core. The complete Android device backends and live game loop remain future work.

## Current readiness after Phase 10

The Android APK remains the Godot prototype plus an ARM64 diagnostic GDExtension. Phases 8-10 add tested, separately compiled runtime foundations; they do not make the original eight-world native game core executable on Android. The bridge deliberately continues to report `game_core_ready=false` and `live_game_memory_bound=false`.

## Phase 11: Godot device bridge

Phase 11 connects the previously isolated Phase 10 adapter to the Android GDExtension and Godot project:
- NsmbAndroidBridge now exposes set_resumed, set_button_mask, set_button, set_touch, clear_touch, and sample_input.
- AndroidRuntime is registered as an autoload. On Android it instantiates the native bridge, forwards Godot InputMap actions to the DS A/B/Select/Start/d-pad/X/Y bit positions, and reads back the sampled DS input frame.
- When the DS lower screen is visible, Android screen touches inside its 256x192 rectangle are translated to DS stylus coordinates. Touches outside that rectangle do not create stylus presses.
- Application focus-out sends a neutral lifecycle state to the adapter; focus-in resumes it and re-synchronizes the held buttons.
- The PCM16LE queue is exposed as push_pcm16le(PackedByteArray) and pop_pcm_stereo(max_frames), returning duplicated stereo float frames suitable for a Godot audio stream pump.

CI validates GDScript parsing, native bridge compilation for Android ARM64, and the Phase 8-10 runtime tests. The input adapter is now connected to Godot's input/lifecycle events and its native sample API can be polled.

**Integration boundary:** the eight-world native game core still does not call AndroidRuntime.input_frame(); DS input frames are not yet consumed by services_frame(). The PCM queue has no game-core producer and no active Android audio output pump yet. This phase therefore verifies the Godot-to-native device API, not original-game execution or audible native-core sound.