#!/usr/bin/env python3
"""Inventory the original game's 32-bit address/host assumptions before ARM64 integration."""
from __future__ import annotations

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]


def read(relative: str) -> str:
    path = ROOT / relative
    if not path.is_file():
        raise RuntimeError(f"Required architecture source is missing: {relative}")
    return path.read_text(encoding="utf-8", errors="replace")


def main() -> int:
    core_build = read("core/build.py")
    hw_header = read("core/hw/hw.h")
    types_header = read("core/game/include/types.h")
    fiber = read("core/platform/host_fiber.cpp")
    state = read("core/platform/state.cpp")

    required = [
        ("original source ABI is still 32-bit x86", 'GAME_TARGET = "i686-pc-cygwin"' in core_build),
        ("hardware header documents 32-bit pointer assumption", "pointer always fits in a u32" in hw_header),
        ("hardware header still casts unmapped DS addresses to pointers", "(void *) (uintptr_t) a" in hw_header),
        ("game scalar ABI retains original 4-byte alignment for 64-bit values",
         "__attribute__((aligned(4)))" in types_header),
        ("fiber backend still contains x86 naked stack-switch assembly", "__declspec(naked)" in fiber),
        ("fiber stack and entry addresses are still stored in 32-bit words",
         "uint32_t sp;" in fiber and "uint32_t sHostSp" in fiber),
        ("rewind/state engine still uses Windows page protection", "VirtualProtect" in state),
        ("rewind/state engine still handles Windows access violations",
         "AddVectoredExceptionHandler" in state or "EXCEPTION_ACCESS_VIOLATION" in state),
    ]

    game_root = ROOT / "core" / "game"
    c_cpp = [p for p in game_root.rglob("*") if p.is_file() and p.suffix.lower() in {".c", ".cc", ".cpp", ".h", ".hpp"}]
    assembly = [p for p in game_root.rglob("*") if p.is_file() and (p.suffix.lower() == ".s" or p.name.endswith("_pc.S"))]

    cast_pattern = re.compile(
        r"\(\s*(?:u32|uint32_t|unsigned\s+int)\s*\)\s*"
        r"(?:\(\s*(?:uintptr_t|UINT_PTR)\s*\)\s*)?[A-Za-z_]\w*"
    )
    pointer_cast_hits = []
    uintptr_hits = []
    for path in c_cpp:
        content = path.read_text(encoding="utf-8", errors="replace")
        for match in cast_pattern.finditer(content):
            line = content.count("\n", 0, match.start()) + 1
            pointer_cast_hits.append((path.relative_to(ROOT).as_posix(), line, match.group(0)))
        if "uintptr_t" in content or "UINT_PTR" in content:
            uintptr_hits.append(path.relative_to(ROOT).as_posix())

    failed = False
    for label, ok in required:
        print(f"[{'FOUND' if ok else 'MISSING'}] {label}")
        failed |= not ok

    print(f"[INFO] game C/C++ source/header files: {len(c_cpp)}")
    print(f"[INFO] ARM-host-incompatible assembly source files: {len(assembly)}")
    print(f"[INFO] candidate 32-bit pointer/integer casts (heuristic): {len(pointer_cast_hits)}")
    print(f"[INFO] files referencing uintptr_t/UINT_PTR: {len(uintptr_hits)}")
    print("[INFO] this inventory is not a proof that every pointer dependency has been found")

    if pointer_cast_hits:
        print("[SAMPLE] candidate casts:")
        for path, line, value in pointer_cast_hits[:12]:
            print(f"  {path}:{line}: {value}")

    if failed:
        print("A known source assumption changed; review this audit before proceeding.", file=sys.stderr)
        return 1

    print("Result: the original game ABI is not yet ARM64-ready.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
