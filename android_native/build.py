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
ANDROID_NATIVE = ROOT / "android_native"
CORE_INCLUDE = ROOT / "core" / "game" / "include"
AUTOLOAD2_INCLUDE = ROOT / "core" / "game" / "libs" / "autoload_2" / "include"
OUT = ANDROID_NATIVE / "bin"
SOURCES = [
    ANDROID_NATIVE / "android_bridge.cpp",
    ANDROID_NATIVE / "guest_address_space.cpp",
    ANDROID_NATIVE / "ds_memory_layout.cpp",
    ANDROID_NATIVE / "ds_memory_bindings.cpp",
    ANDROID_NATIVE / "host_fiber_runtime.cpp",
    ANDROID_NATIVE / "host_fiber_context.S",
    ANDROID_NATIVE / "portable_state_snapshot.cpp",
    ANDROID_NATIVE / "android_runtime_adapter.cpp",
    EXT / "gd.cpp",
]


def run(command: list[str]) -> None:
    print("+", " ".join(command), flush=True)
    subprocess.run(command, cwd=ROOT, check=True)


def include_flags() -> list[str]:
    return [
        f"-I{EXT}",
        f"-I{ANDROID_NATIVE}",
        f"-I{CORE_INCLUDE}",
        f"-I{AUTOLOAD2_INCLUDE}",
    ]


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
        *include_flags(),
        *extra,
        *(str(source) for source in SOURCES),
        "-o",
        str(output),
    ]
    run(command)


def build_abi_probes() -> None:
    clang = shutil.which("clang++")
    if not clang:
        raise RuntimeError("clang++ is required for the i686 guest-ABI layout probe.")
    probe32 = ANDROID_NATIVE / "tests" / "game_abi_32bit_probe.cpp"
    run([
        clang,
        "--target=i686-unknown-linux-gnu",
        "-std=c++17",
        "-fsyntax-only",
        f"-I{ANDROID_NATIVE}",
        f"-I{CORE_INCLUDE}",
        f"-I{AUTOLOAD2_INCLUDE}",
        str(probe32),
    ])


def build_guest_address_tests(compiler: str) -> None:
    output = OUT / "host-tests" / "guest_address_space_tests"
    output.parent.mkdir(parents=True, exist_ok=True)
    test_source = ANDROID_NATIVE / "tests" / "guest_address_space_tests.cpp"
    address_source = ANDROID_NATIVE / "guest_address_space.cpp"
    layout_source = ANDROID_NATIVE / "ds_memory_layout.cpp"
    bindings_source = ANDROID_NATIVE / "ds_memory_bindings.cpp"
    run([
        compiler,
        "-std=c++17",
        "-O2",
        "-Wall",
        "-Wextra",
        "-Werror",
        *include_flags(),
        str(test_source),
        str(address_source),
        str(layout_source),
        str(bindings_source),
        "-o",
        str(output),
    ])
    subprocess.run([str(output)], cwd=ROOT, check=True)
    build_abi_probes()
    build_phase8_10_tests(compiler)


def build_phase8_10_tests(compiler: str) -> None:
    output = OUT / "host-tests" / "phase8_10_runtime_tests"
    test_source = ANDROID_NATIVE / "tests" / "phase8_10_runtime_tests.cpp"
    run([
        compiler,
        "-std=c++17",
        "-O2",
        "-Wall",
        "-Wextra",
        "-Werror",
        *include_flags(),
        str(test_source),
        str(ANDROID_NATIVE / "host_fiber_runtime.cpp"),
        str(ANDROID_NATIVE / "host_fiber_context.S"),
        str(ANDROID_NATIVE / "portable_state_snapshot.cpp"),
        str(ANDROID_NATIVE / "android_runtime_adapter.cpp"),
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
    # Prefer the exact NDK version installed by android-prototype.yml. GitHub's
    # runner may also expose ANDROID_NDK_HOME pointing at an older side-by-side
    # NDK; using that first makes the build silently ignore the pinned version.
    candidates = []
    android_home = os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT")
    if android_home:
        candidates.append(str(Path(android_home) / "ndk" / "29.0.14206865"))
    candidates.extend([
        os.environ.get("ANDROID_NDK_ROOT"),
        os.environ.get("ANDROID_NDK_HOME"),
    ])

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

    # This intentionally proves the unchanged source structure has a different
    # native layout on ARM64; it must not be silently treated as a 32-bit ABI.
    run([
        str(compiler),
        "-std=c++17",
        "-fsyntax-only",
        f"-I{ANDROID_NATIVE}",
        f"-I{CORE_INCLUDE}",
        f"-I{AUTOLOAD2_INCLUDE}",
        str(ANDROID_NATIVE / "tests" / "game_abi_arm64_probe.cpp"),
    ])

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
