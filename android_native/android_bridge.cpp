#include "gd.h"
#include "guest_address_space.h"
#include "ds_memory_layout.h"
#include "ds_memory_bindings.h"
#include "guest_ptr32.h"
#include "guest_thread_abi32.h"
#include "host_fiber_runtime.h"
#include "portable_state_snapshot.h"
#include "android_runtime_adapter.h"
#include "thread_scheduler_2.h"

#include <stdint.h>

namespace {

struct AndroidBridge {};

void *create_bridge() {
    return new AndroidBridge();
}

void destroy_bridge(void *instance) {
    delete static_cast<AndroidBridge *>(instance);
}

const char *architecture_name() {
#if defined(__aarch64__)
    return "aarch64";
#elif defined(__x86_64__)
    return "x86_64";
#else
    return "unknown";
#endif
}

void get_diagnostics(void *, const void *const *, gd::Var &ret) {
    gd::Dict result;
    result.set("bridge_loaded", gd::Var::boolean(true));
    result.set("game_core_ready", gd::Var::boolean(false));
    result.set("guest_address_mapper_ready", gd::Var::boolean(true));
    result.set("guest_address_self_test", gd::Var::boolean(vd::guest::self_test()));
    result.set("guest_address_model", gd::Var::text("uint32_t guest addresses mapped to native-width host pointers"));
    result.set("ds_memory_layout_ready", gd::Var::boolean(vd::ds::validate_layout()));
    result.set("ds_memory_layout_self_test", gd::Var::boolean(vd::ds::self_test()));
    result.set("ds_memory_region_count", gd::Var::integer(static_cast<int64_t>(vd::ds::region_count())));
    result.set("ds_memory_bindings_api_ready", gd::Var::boolean(true));
    result.set("ds_memory_bindings_self_test", gd::Var::boolean(vd::ds::bindings_self_test()));
    result.set("ds_memory_bindings_scope", gd::Var::text(
        "checked caller-owned backing buffers; self-test uses stand-in buffers, not live game-core memory"
    ));
    result.set("live_game_memory_bound", gd::Var::boolean(false));
    result.set("guest_pointer_wrapper_bytes",
               gd::Var::integer(static_cast<int64_t>(sizeof(vd::guest::GuestPtr32<uint8_t>))));
    result.set("game_osthread_32bit_reference_bytes", gd::Var::integer(0xc0));
    result.set("guest_osthread_abi32_bytes", gd::Var::integer(
        static_cast<int64_t>(sizeof(vd::guest::abi32::OSThread32))));
    result.set("guest_osthread_abi32_self_test", gd::Var::boolean(
        sizeof(vd::guest::abi32::OSThread32) == 0xc0 &&
        sizeof(vd::guest::abi32::OSThreadInfo32) == 0x10));
    result.set("guest_thread_abi32_scope", gd::Var::text(
        "fixed-width guest-memory mirror only; not a live host scheduler object"
    ));
    result.set("native_scheduler_migrated", gd::Var::boolean(false));
    result.set("phase8_host_fiber_api_ready", gd::Var::boolean(true));
    result.set("phase8_host_fiber_context_bytes",
               gd::Var::integer(static_cast<int64_t>(sizeof(vd::runtime::FiberContext))));
    result.set("phase9_portable_snapshot_api_ready", gd::Var::boolean(true));
    result.set("phase10_input_audio_adapter_api_ready", gd::Var::boolean(true));
    result.set("phase10_ds_input_button_bits", gd::Var::integer(12));
    result.set("game_osthread_arm64_native_bytes",
               gd::Var::integer(static_cast<int64_t>(sizeof(OSThread))));
    result.set("game_osthread_matches_32bit_abi",
               gd::Var::boolean(sizeof(OSThread) == 0xc0));
    result.set("architecture", gd::Var::text(architecture_name()));
    result.set("pointer_bits", gd::Var::integer(sizeof(void *) * 8));
#if defined(__ANDROID__)
    result.set("platform", gd::Var::text("android"));
#else
    result.set("platform", gd::Var::text("linux-host"));
#endif
    result.set("game_code_abi", gd::Var::text("i686-pc-cygwin (32-bit x86)"));
    result.set("message", gd::Var::text(
        "Android ARM64 diagnostic bridge loaded. Phases 8-10 runtime APIs are present and separately tested; the original game core is not running."
    ));

    gd::List blockers;
    blockers.add(gd::Var::text("The game source build still targets i686-pc-cygwin."));
    blockers.add(gd::Var::text("DS memory bindings are tested with stand-in buffers; live hw_* arrays are not linked into this bridge."));
    blockers.add(gd::Var::text("A fixed 0xc0-byte Guest OSThread mirror now exists, but the original scheduler still uses native pointer-bearing OSThread objects and has not been migrated."));
    blockers.add(gd::Var::text("host_fiber.cpp still depends on x86 naked assembly, Windows FS/TIB state, and VirtualAlloc/VirtualFree; Android ARM64 stack switching is not implemented."));
    blockers.add(gd::Var::text("ROM file offsets and dynamically loaded overlay data are not yet represented as guest mappings."));
    blockers.add(gd::Var::text("The current core launcher and IPC use Win32 process, mapping, and event APIs."));
    blockers.add(gd::Var::text("The game host still uses x86 stack switching and Windows virtual-memory fault handling."));
    blockers.add(gd::Var::text("Phases 8-10 add isolated tested APIs: a host context-switch fiber, pointer-free caller-supplied memory snapshots, DS input mapping, and an SPSC PCM queue."));
    blockers.add(gd::Var::text("The new fiber backend is not wired into core/platform/sys_irq.cpp; the original scheduler still depends on the Windows/x86 host_fiber implementation."));
    blockers.add(gd::Var::text("Portable snapshots cover only caller-supplied regions and do not yet capture live hw_* memory, overlay lifetimes, thread stacks, or complete game state."));
    blockers.add(gd::Var::text("The Android input/audio adapter and PCM queue are not yet connected to Godot events, an Android audio callback, or the original game core."));
    blockers.add(gd::Var::text("Android application lifecycle, ROM/overlay mapping, live save integration, and Win32 process/IPC replacement remain outstanding."));
    result.set("remaining_port_work", blockers.var());
    ret = result.var();
}

const gd::MethodDef METHODS[] = {
    {"diagnostics", get_diagnostics, 0, {}, GDEXTENSION_VARIANT_TYPE_DICTIONARY},
};

const gd::ClassDef CLASS = {
    "NsmbAndroidBridge",
    create_bridge,
    destroy_bridge,
    METHODS,
    1,
};

void initialize(void *, GDExtensionInitializationLevel level) {
    if (level == GDEXTENSION_INITIALIZATION_SCENE) {
        gd::add_class(CLASS);
    }
}

void deinitialize(void *, GDExtensionInitializationLevel level) {
    if (level == GDEXTENSION_INITIALIZATION_SCENE) {
        gd::remove_class(CLASS);
    }
}

} // namespace

#if defined(_WIN32)
#define VD_EXPORT __declspec(dllexport)
#else
#define VD_EXPORT __attribute__((visibility("default")))
#endif

extern "C" VD_EXPORT GDExtensionBool nsmb_android_bridge_init(
    GDExtensionInterfaceGetProcAddress get_proc_address,
    GDExtensionClassLibraryPtr library,
    GDExtensionInitialization *initialization
) {
    if (!gd::init(get_proc_address, library)) {
        return 0;
    }

    initialization->minimum_initialization_level = GDEXTENSION_INITIALIZATION_SCENE;
    initialization->userdata = nullptr;
    initialization->initialize = initialize;
    initialization->deinitialize = deinitialize;
    return 1;
}
