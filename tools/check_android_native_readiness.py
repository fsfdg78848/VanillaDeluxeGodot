#!/usr/bin/env python3
"""Fail if the known Windows/x86 game-core blockers silently disappear without re-audit."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]


def read(path: str) -> str:
    file = ROOT / path
    if not file.is_file():
        raise RuntimeError(f"Required source file is missing: {path}")
    return file.read_text(encoding="utf-8", errors="replace")


checks = [
    (
        "Original game compiler is still 32-bit x86",
        "core/build.py",
        'GAME_TARGET = "i686-pc-cygwin"',
    ),
    (
        "PC extension/game launcher still uses the Windows process model",
        "core/ext/link_win.cpp",
        "CreateProcessW",
    ),
    (
        "PC IPC still uses Win32 shared mappings",
        "core/ext/link_win.cpp",
        "CreateFileMappingW",
    ),
    (
        "Core still depends on Windows memory protection and exception handlers",
        "core/platform/state.cpp",
        "VirtualProtect",
    ),
    (
        "Game thread switching still contains x86 naked assembly",
        "core/platform/host_fiber.cpp",
        "__declspec(naked)",
    ),
    (
        "ARM64 host fiber backend is present as a separate runtime",
        "android_native/host_fiber_runtime.cpp",
        "fiber_context_switch",
    ),
    (
        "Portable snapshots use explicit guest region identities",
        "android_native/portable_state_snapshot.cpp",
        "guest_base",
    ),
    (
        "Runtime input follows DS pad-bit layout",
        "android_native/android_runtime_adapter.h",
        "kButtonA = 1u << 0",
    ),
    (
        "Godot bridge exposes lifecycle and input methods",
        "android_native/android_bridge.cpp",
        '"sample_input"',
    ),
    (
        "Godot autoload forwards InputMap to the native DS adapter",
        "scripts/port/android_runtime.gd",
        "Input.is_action_pressed(action)",
    ),
    (
        "Android runtime is registered as a project autoload",
        "project.godot",
        'AndroidRuntime="*res://scripts/port/android_runtime.gd"',
    ),
    (
        "Android bridge correctly reports that the original game is not ready",
        "android_native/android_bridge.cpp",
        '"game_core_ready", gd::Var::boolean(false)',
    ),
]

failed = False
for label, path, needle in checks:
    found = needle in read(path)
    print(f"[{'OK' if found else 'FAIL'}] {label}")
    failed |= not found

if failed:
    print(
        "At least one architecture assumption changed. Re-audit the native port "
        "before changing the Android readiness report.",
        file=sys.stderr,
    )
    raise SystemExit(1)

print("Result: ARM64 GDExtension bridge only; full game core remains blocked.")
