# Phase 11 — Godot device bridge

## Input path

scripts/port/android_runtime.gd is an Android-only autoload. It instantiates NsmbAndroidBridge when the extension is registered and forwards the active Godot InputMap state each frame.

| Godot action | DS pad bit |
|---|---|
| jump | A |
| run | B |
| use_item | Select |
| pause | Start |
| move_right / move_left / move_up / move_down | D-pad |
| powerup_action | X |
| tail_attack | Y |

The native adapter retains the DS convention used by services_frame(pad, x, y): pad bits are pressed-high here and become active-low register values in the original services layer.

## Stylus mapping

When the DS bottom screen is visible, one Android touch pointer at a time is captured only within the displayed lower-screen rectangle:
- Below mode: origin (64, 216) in a 384x408 logical viewport.
- Side Panel mode: origin (384, 12) in a 640x216 logical viewport.

Coordinates are passed as integer pixels within 256x192. Leaving the rectangle or releasing the pointer clears the stylus press.

## Application lifecycle

Focus-out disables input and clears held buttons, stylus state, and microphone strength in the native adapter. Focus-in re-enables input and immediately samples the current actions.

## PCM queue API

- push_pcm16le(PackedByteArray): accepts bounded little-endian signed 16-bit mono chunks.
- pop_pcm_stereo(max_frames): returns up to 4096 duplicated stereo float frames as PackedVector2Array.

The queue is a single-producer/single-consumer handoff and does not allocate during push/pop. It is only an exposed data path: no game-core producer or Android audio output pump is connected yet.

## What remains

The original game core still needs to poll AndroidRuntime.input_frame() and pass the result into services_frame(). Its sound engine must write PCM samples, and an Android/Godot playback pump must drain the queue. This work does not claim the native game core is running.