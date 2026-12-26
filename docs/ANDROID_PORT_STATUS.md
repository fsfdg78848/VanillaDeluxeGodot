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
