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

constexpr size_t kPcmCapacity = 32768;
constexpr size_t kMaxPcmPush = 8192;
constexpr size_t kMaxPcmPop = 4096;

struct AndroidBridge {
    vd::runtime::AndroidInputAdapter input;
    vd::runtime::PcmSampleRing<kPcmCapacity> pcm;
};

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

void get_diagnostics(void *self, const void *const *, gd::Var &ret) {
    const AndroidBridge *bridge = static_cast<const AndroidBridge *>(self);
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
    result.set("phase11_godot_device_api_ready", gd::Var::boolean(true));
    result.set("phase11_input_instance_ready", gd::Var::boolean(bridge != nullptr));
    result.set("phase11_pcm_queue_capacity_samples", gd::Var::integer(static_cast<int64_t>(kPcmCapacity)));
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
        "Android ARM64 diagnostic bridge loaded. Phase 11 Godot input/lifecycle and PCM queue APIs are exposed; the original game core is not running."
    ));

    gd::List blockers;
    blockers.add(gd::Var::text("The game source build still targets i686-pc-cygwin."));
    blockers.add(gd::Var::text("DS memory bindings are tested with stand-in buffers; live hw_* arrays are not linked into this bridge."));
    blockers.add(gd::Var::text("A fixed 0xc0-byte Guest OSThread mirror now exists, but the original scheduler still uses native pointer-bearing OSThread objects and has not been migrated."));
    blockers.add(gd::Var::text("The original core launcher and IPC use Win32 process, mapping, and event APIs."));
    blockers.add(gd::Var::text("The new fiber backend is not wired into core/platform/sys_irq.cpp; the original scheduler still depends on the Windows/x86 host_fiber implementation."));
    blockers.add(gd::Var::text("Portable snapshots cover only caller-supplied regions and do not yet capture live hw_* memory, overlay lifetimes, thread stacks, or complete game state."));
    blockers.add(gd::Var::text("Phase 11 forwards Godot InputMap button states and app focus state to the Android adapter. The original DS game loop does not yet consume these frames."));
    blockers.add(gd::Var::text("The PCM queue is exposed to GDScript, but no original-core audio producer or native audio callback is connected yet."));
    blockers.add(gd::Var::text("ROM/overlay mapping, live save integration, and the complete Android game lifecycle remain outstanding."));
    result.set("remaining_port_work", blockers.var());
    ret = result.var();
}

void set_resumed(void *self, const void *const *args, gd::Var &ret) {
    AndroidBridge *bridge = static_cast<AndroidBridge *>(self);
    bridge->input.set_resumed(gd::to_bool(args[0]));
    ret = gd::Var::boolean(true);
}

void set_button_mask(void *self, const void *const *args, gd::Var &ret) {
    AndroidBridge *bridge = static_cast<AndroidBridge *>(self);
    const uint32_t mask = static_cast<uint32_t>(gd::to_int(args[0]));
    bridge->input.set_button_mask(mask);
    ret = gd::Var::boolean(true);
}

void set_button(void *self, const void *const *args, gd::Var &ret) {
    AndroidBridge *bridge = static_cast<AndroidBridge *>(self);
    const uint32_t mask = static_cast<uint32_t>(gd::to_int(args[0]));
    bridge->input.set_button(mask, gd::to_bool(args[1]));
    ret = gd::Var::boolean(true);
}

void set_touch(void *self, const void *const *args, gd::Var &ret) {
    AndroidBridge *bridge = static_cast<AndroidBridge *>(self);
    const int x = static_cast<int>(gd::to_int(args[0]));
    const int y = static_cast<int>(gd::to_int(args[1]));
    const bool pressed = gd::to_bool(args[2]);
    ret = gd::Var::boolean(bridge->input.set_touch(x, y, pressed));
}

void clear_touch(void *self, const void *const *, gd::Var &ret) {
    AndroidBridge *bridge = static_cast<AndroidBridge *>(self);
    bridge->input.clear_touch();
    ret = gd::Var::boolean(true);
}

void sample_input(void *self, const void *const *, gd::Var &ret) {
    const AndroidBridge *bridge = static_cast<const AndroidBridge *>(self);
    const vd::runtime::RuntimeInputFrame frame = bridge->input.sample();
    gd::Dict result;
    result.set("pad_bits", gd::Var::integer(static_cast<int64_t>(frame.pad_bits)));
    result.set("touch_x", gd::Var::integer(frame.touch_x));
    result.set("touch_y", gd::Var::integer(frame.touch_y));
    ret = result.var();
}

// GDScript sends little-endian signed PCM16 in bounded chunks. The core audio
// output can become the producer later without changing the Android consumer API.
void push_pcm16le(void *self, const void *const *args, gd::Var &ret) {
    AndroidBridge *bridge = static_cast<AndroidBridge *>(self);
    gd::View bytes(args[0]);
    if (bytes.type != GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY ||
        bytes.data == nullptr || bytes.size <= 0 || (bytes.size & 1) != 0 ||
        static_cast<size_t>(bytes.size / 2) > kMaxPcmPush) {
        ret = gd::Var::boolean(false);
        return;
    }
    int16_t samples[kMaxPcmPush];
    const uint8_t *source = static_cast<const uint8_t *>(bytes.data);
    const size_t count = static_cast<size_t>(bytes.size / 2);
    for (size_t i = 0; i < count; ++i) {
        const uint16_t raw = static_cast<uint16_t>(source[i * 2]) |
                             (static_cast<uint16_t>(source[i * 2 + 1]) << 8);
        samples[i] = static_cast<int16_t>(raw);
    }
    ret = gd::Var::boolean(bridge->pcm.push(samples, count));
}

struct StereoFrame {
    float left;
    float right;
};
static_assert(sizeof(StereoFrame) == 8, "Godot Vector2 storage must be two floats");

void pop_pcm_stereo(void *self, const void *const *args, gd::Var &ret) {
    AndroidBridge *bridge = static_cast<AndroidBridge *>(self);
    int64_t requested = gd::to_int(args[0]);
    if (requested <= 0) {
        gd::Packed empty(GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY);
        ret = empty.var();
        return;
    }
    if (requested > static_cast<int64_t>(kMaxPcmPop)) {
        requested = static_cast<int64_t>(kMaxPcmPop);
    }

    int16_t samples[kMaxPcmPop];
    const size_t count = bridge->pcm.pop(samples, static_cast<size_t>(requested));
    gd::Packed output(GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY);
    output.resize(static_cast<int64_t>(count));
    StereoFrame *frames = static_cast<StereoFrame *>(output.data());
    for (size_t i = 0; i < count; ++i) {
        const float sample = static_cast<float>(samples[i]) / 32768.0f;
        frames[i] = {sample, sample};
    }
    ret = output.var();
}

const gd::MethodDef METHODS[] = {
    {"diagnostics", get_diagnostics, 0, {}, GDEXTENSION_VARIANT_TYPE_DICTIONARY},
    {"set_resumed", set_resumed, 1, {GDEXTENSION_VARIANT_TYPE_BOOL}, GDEXTENSION_VARIANT_TYPE_BOOL},
    {"set_button_mask", set_button_mask, 1, {GDEXTENSION_VARIANT_TYPE_INT}, GDEXTENSION_VARIANT_TYPE_BOOL},
    {"set_button", set_button, 2, {GDEXTENSION_VARIANT_TYPE_INT, GDEXTENSION_VARIANT_TYPE_BOOL}, GDEXTENSION_VARIANT_TYPE_BOOL},
    {"set_touch", set_touch, 3, {GDEXTENSION_VARIANT_TYPE_INT, GDEXTENSION_VARIANT_TYPE_INT, GDEXTENSION_VARIANT_TYPE_BOOL}, GDEXTENSION_VARIANT_TYPE_BOOL},
    {"clear_touch", clear_touch, 0, {}, GDEXTENSION_VARIANT_TYPE_BOOL},
    {"sample_input", sample_input, 0, {}, GDEXTENSION_VARIANT_TYPE_DICTIONARY},
    {"push_pcm16le", push_pcm16le, 1, {GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY}, GDEXTENSION_VARIANT_TYPE_BOOL},
    {"pop_pcm_stereo", pop_pcm_stereo, 1, {GDEXTENSION_VARIANT_TYPE_INT}, GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY},
};

const gd::ClassDef CLASS = {
    "NsmbAndroidBridge",
    create_bridge,
    destroy_bridge,
    METHODS,
    static_cast<int>(sizeof(METHODS) / sizeof(METHODS[0])),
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
