#include "gd.h"
#include "guest_address_space.h"
#include "ds_memory_layout.h"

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
    result.set("ds_memory_layout_model", gd::Var::text(
        "7 source-backed DS windows; 32MB low-address mirror over 32KB; main arena excludes host-only growth"
    ));
    result.set("architecture", gd::Var::text(architecture_name()));
    result.set("pointer_bits", gd::Var::integer(sizeof(void *) * 8));
#if defined(__ANDROID__)
    result.set("platform", gd::Var::text("android"));
#else
    result.set("platform", gd::Var::text("linux-host"));
#endif
    result.set("game_code_abi", gd::Var::text("i686-pc-cygwin (32-bit x86)"));
    result.set("message", gd::Var::text(
        "Android ARM64 GDExtension bridge loaded. The original 32-bit Windows game core is not yet ported."
    ));

    gd::List blockers;
    blockers.add(gd::Var::text("The game source build still targets i686-pc-cygwin."));
    blockers.add(gd::Var::text("The guest mapper and DS memory catalog are tested standalone; original game sources do not use them yet."));
    blockers.add(gd::Var::text("ROM file offsets and dynamically loaded overlay data are not yet represented as guest mappings."));
    blockers.add(gd::Var::text("The current core launcher and IPC use Win32 process, mapping, and event APIs."));
    blockers.add(gd::Var::text("The game host still uses x86 stack switching and Windows virtual-memory fault handling."));
    blockers.add(gd::Var::text("Android audio, input, threading, and save integration are not yet implemented for the full core."));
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
