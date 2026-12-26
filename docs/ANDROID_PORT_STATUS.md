# Android port status

## Phase 1: Godot Android export (prototype only)

This phase adds an ARM64 Android export path for the project that is currently selected by `project.godot`.

The current startup scene is `scenes/port/rom_loader.tscn`. It uses the GDScript implementation under `scripts/port/`; after a ROM is loaded, its current play path enters the first-level prototype (`scenes/port/world_1_1.tscn`). The resulting APK is therefore an **Android packaging and device-smoke-test build of the Godot prototype**, not the complete eight-world PC release.

The prototype asks the player to select their own compatible game dump. No game ROM or extracted game data is added to this repository or to the build workflow.

## Why this is not yet the full PC port

The complete PC game is a separate native path:

- `scripts/core/core_native.gd` only loads `nsmb_core.windows.x86_64.dll` and explicitly rejects platforms other than Windows x86-64.
- It starts `nsmb_core.exe` as a separate process.
- `core/build.py` targets the 32-bit `i686-pc-cygwin` game ABI and uses Windows COFF/SDK linking.
- `core/ext/build.py`, `core/ext/nsmb_core.cpp`, and `core/ext/link_win.cpp` depend on Windows APIs, process creation, shared mappings, and Windows synchronization.

An Android export preset cannot make those binaries run on ARM64. The complete native core needs a separate Android architecture: an ARM64 GDExtension/native library, a replacement for the Windows process/IPC layer, and Android-compatible audio, input, threading, and file handling. The current phase deliberately does not pretend that this work is complete.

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

- `android_native/android_bridge.cpp`: registers `NsmbAndroidBridge` with Godot and reports the native platform, pointer width, original game ABI, and remaining blockers.
- `android_native/nsmb_android_bridge.gdextension`: selects a Linux x86-64 library for the Linux CI editor scan and an Android ARM64 library for the debug APK.
- `android_native/build.py`: builds the Linux editor-load library and the Android ARM64 shared library with the NDK.
- `tools/check_android_native_readiness.py`: guards the known architecture blockers so this probe cannot silently be mistaken for a working game core.

The extension uses Godot's `android.debug.arm64` feature tags for the debug ARM64 library. The APK ABI directory remains `arm64-v8a`. See the [Godot 4.8 GDExtension file reference](https://docs.godotengine.org/en/4.8/engine_details/engine_api/gdextension/gdextension_file.html) for the platform and architecture tags.

## Why the full core is not linked yet

The existing build is more than a Windows wrapper around portable game code:

1. `core/build.py` compiles the original game sources with `GAME_TARGET = "i686-pc-cygwin"`. That is a 32-bit x86 game ABI, not ARM64.
2. `core/ext/link_win.cpp` uses Win32 process creation, shared file mappings, events, and process handles to launch and communicate with a separate game process.
3. `core/platform/host_fiber.cpp` switches game stacks with x86 naked assembly and stores stack/function/argument addresses in 32-bit fields.
4. `core/platform/state.cpp` relies on Windows page-protection changes, access-violation handlers, and SSE2 page copies to capture state.
5. The existing audio and controller backends include Windows-specific APIs (`snd_out_win.cpp`, `usb_win.cpp`).

A 64-bit Android GDExtension cannot load the existing 32-bit Windows executable or Windows DLL. Merely compiling replacements for `link_win.cpp` would not fix the game ABI, stack switching, memory/state model, or hardware backends.

## What this phase proves

- The project can build a separate native GDExtension shared library for `arm64-v8a` with the configured Android NDK.
- Godot's Android export can package that library alongside the GDScript prototype.
- The native bridge can register a Godot class and return diagnostics through the GDExtension interface.
- `CoreNative.why()` can distinguish “bridge loaded, game core not ported” from “bridge failed to load”.

It does **not** prove that the original DS game C++ sources compile for ARM64, run on Android, or expose the original `NsmbCore` class.

## Next implementation milestones

1. **Game ABI and memory model:** choose and validate an ARM64 representation for the original game's 32-bit address assumptions, overlay layout, function pointers, and pointer-bearing save/state data. This is the gating item.
2. **Threading and memory services:** replace the Windows x86 fiber switch, stack persistence, virtual-memory protection, and exception-driven state capture. Keep rewind/run-ahead disabled until a safe Android implementation exists.
3. **System I/O:** port ROM/file access, durable save files, audio output, controller/USB input, and application lifecycle handling to Android.
4. **Core integration:** compile the actual game and hardware sources into the Android native library, add ROM boot/step/frame/audio methods, and test them against the existing GDScript prototype.
5. **Feature parity and profiling:** only then enable the world map, all worlds, Deluxe graphics, multiplayer, and other native-core features.

Do not mark the full Android port ready until the bridge reports a real core implementation and device testing confirms it.

## Phase 4: 32-bit guest address-space foundation

A checked address-space module now maps explicit `uint32_t` guest addresses to native-width host pointers. It rejects overlapping or out-of-range guest regions, checks translation bounds and write permissions, supports reverse mapping, and verifies typed alignment. CI runs deterministic host tests and links the same implementation into the Android ARM64 bridge.

This module is deliberately **not yet wired into the original game sources**. The current game build still targets `i686-pc-cygwin`, the original hardware header returns raw pointers for unmapped DS addresses, game structures assume 32-bit pointers, host fibers use x86 assembly, and rewind/state capture depends on Windows memory protection. See [ANDROID_ABI_GUEST_ADDRESS_SPACE.md](ANDROID_ABI_GUEST_ADDRESS_SPACE.md).

## Test checklist on a real Android device

1. Install the debug APK and confirm it starts without a missing-library error.
2. Open the native file picker and select a compatible user-provided ROM.
3. Confirm the local extraction/cache completes and survives an app restart.
4. Confirm the current first-level prototype opens and check audio, screen scaling, orientation, and touch input.
5. Record crashes and logcat output before beginning the Android native-core work.

## Follow-on phases

1. Finish the Android prototype UX: touch controls, mobile menu/layout, lifecycle pause/resume, and file-picker/cache testing.
2. Design and implement the Android-native host/core boundary, replacing the Windows-only executable and IPC implementation.
3. Build and test the actual eight-world native core for ARM64, including Classic graphics, sound, save data, co-op, and online behavior.
4. Port and profile the optional 3D Deluxe renderer on mobile; keep expensive PC-only features disabled or capability-gated where needed.

Do not label the Phase 1 artifact as a full Android port until the native-core phases and device tests are complete.
