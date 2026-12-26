#!/usr/bin/env python3
"""Build the Android ARM64 GDExtension bring-up bridge.

This is deliberately separate from core/build.py: it does not compile or claim
to run the original 32-bit game core.
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXT = ROOT / "core" / "ext"
OUT = ROOT / "android_native" / "bin"
SOURCES = [
    ROOT / "android_native" / "android_bridge.cpp",
    ROOT / "android_native" / "guest_address_space.cpp",
    ROOT / "android_native" / "ds_memory_layout.cpp",
    EXT / "gd.cpp",
]
INCLUDE = EXT


def run(command: list[str]) -> None:
    print("+", " ".join(command), flush=True)
    subprocess.run(command, cwd=ROOT, check=True)


def build_shared(compiler: str, output: Path, extra: list[str]) -> None:
    output.parent.mkdir(parents=True, exist_ok=True)
    command = [
        compiler,
        "-std=c++17",
        "-O2",
        "-fPIC",
        "-fvisibility=hidden",
        "-fno-exceptions",
        "-fno-rtti",
        "-shared",
        f"-I{INCLUDE}",
        f"-I{ROOT / 'android_native'}",
        *extra,
        *(str(source) for source in SOURCES),
        "-o",
        str(output),
    ]
    run(command)


def build_guest_address_tests(compiler: str) -> None:
    output = OUT / "host-tests" / "guest_address_space_tests"
    output.parent.mkdir(parents=True, exist_ok=True)
    test_source = ROOT / "android_native" / "tests" / "guest_address_space_tests.cpp"
    address_source = ROOT / "android_native" / "guest_address_space.cpp"
    layout_source = ROOT / "android_native" / "ds_memory_layout.cpp"
    run([
        compiler,
        "-std=c++17",
        "-O2",
        "-Wall",
        "-Wextra",
        "-Werror",
        f"-I{ROOT / 'android_native'}",
        str(test_source),
        str(address_source),
        str(layout_source),
        "-o",
        str(output),
    ])
    subprocess.run([str(output)], cwd=ROOT, check=True)


def build_linux_host() -> None:
    compiler = os.environ.get("CXX") or shutil.which("clang++") or shutil.which("c++")
    if not compiler:
        raise RuntimeError("No host C++ compiler found (set CXX or install clang++).")
    build_guest_address_tests(compiler)
    output = OUT / "linux.x86_64" / "libnsmb_android_bridge.so"
    build_shared(compiler, output, ["-Wl,--no-undefined"])
    print(f"Built Linux editor-load bridge: {output.relative_to(ROOT)}")


def find_ndk() -> Path:
    candidates = [
        os.environ.get("ANDROID_NDK_ROOT"),
        os.environ.get("ANDROID_NDK_HOME"),
    ]
    android_home = os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT")
    if android_home:
        candidates.append(str(Path(android_home) / "ndk" / "29.0.14206865"))

    for candidate in candidates:
        if candidate and (Path(candidate) / "toolchains" / "llvm").is_dir():
            return Path(candidate)

    raise RuntimeError(
        "Android NDK not found. Set ANDROID_NDK_ROOT or install "
        "ndk;29.0.14206865 under ANDROID_HOME."
    )


def build_android_arm64() -> None:
    ndk = find_ndk()
    host_tag = "linux-x86_64" if sys.platform.startswith("linux") else None
    if host_tag is None:
        raise RuntimeError(f"Unsupported NDK host for this script: {sys.platform}")
    compiler = ndk / "toolchains" / "llvm" / "prebuilt" / host_tag / "bin" / "aarch64-linux-android29-clang++"
    if not compiler.is_file():
        raise RuntimeError(f"NDK ARM64 compiler not found: {compiler}")

    output = OUT / "android.arm64" / "libnsmb_android_bridge.so"
    build_shared(str(compiler), output, ["-Wl,--no-undefined"])
    print(f"Built Android ARM64 bridge: {output.relative_to(ROOT)}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--linux-host", action="store_true", help="build the Linux x86-64 editor-load library")
    parser.add_argument("--android-arm64", action="store_true", help="build the Android ARM64 library")
    parser.add_argument("--all", action="store_true", help="build both libraries")
    args = parser.parse_args()

    do_linux = args.all or args.linux_host
    do_android = args.all or args.android_arm64
    if not do_linux and not do_android:
        parser.error("choose --linux-host, --android-arm64, or --all")

    try:
        if do_linux:
            build_linux_host()
        if do_android:
            build_android_arm64()
    except (OSError, RuntimeError, subprocess.CalledProcessError) as exc:
        print(f"Native bridge build failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
