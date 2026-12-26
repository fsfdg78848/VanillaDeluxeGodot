#pragma once

// Fixed-width mirrors of the DS SDK scheduler structures. These types model
// guest-memory bytes on every host architecture; they are not native scheduler
// objects and must never be cast to the SDK's pointer-bearing structs.
#include "types.h"

namespace vd::guest::abi32 {

template <typename T>
struct GuestDataPtr32 {
    u32 address;
};

struct GuestCodePtr32 {
    u32 address;
};

struct OSThread32;
struct OSMutex32;

struct OSThreadQueue32 {
    GuestDataPtr32<OSThread32> head;
    GuestDataPtr32<OSThread32> tail;
};

struct OSMutexQueue32 {
    GuestDataPtr32<OSMutex32> head;
    GuestDataPtr32<OSMutex32> tail;
};

struct OSMutex32 {
    OSThreadQueue32 queue;
    GuestDataPtr32<OSThread32> holder;
    u32 lock_count;
    GuestDataPtr32<OSMutex32> next;
    GuestDataPtr32<OSMutex32> prev;
};

struct OSThread32 {
    u32 cpsr;                  // 0x00
    u32 r0;                    // 0x04
    u32 r1;                    // 0x08
    u32 r2;                    // 0x0c
    u32 r3;                    // 0x10
    u32 r4;                    // 0x14
    u32 r5;                    // 0x18
    u32 r6;                    // 0x1c
    u32 r7;                    // 0x20
    u32 r8;                    // 0x24
    u32 r9;                    // 0x28
    u32 r10;                   // 0x2c
    u32 r11;                   // 0x30
    u32 r12;                   // 0x34
    GuestDataPtr32<u8> sp;         // 0x38
    GuestCodePtr32 lr;              // 0x3c
    u32 pc_plus4;              // 0x40
    GuestDataPtr32<u8> sp_svc;     // 0x44
    u8 cp_context[0x1c];       // 0x48
    u32 state;                 // 0x64
    GuestDataPtr32<OSThread32> next;    // 0x68
    u32 id;                    // 0x6c
    u32 priority;              // 0x70
    u32 profiler;              // 0x74
    GuestDataPtr32<OSThreadQueue32> queue; // 0x78
    GuestDataPtr32<OSThread32> link_prev;  // 0x7c
    GuestDataPtr32<OSThread32> link_next;  // 0x80
    GuestDataPtr32<OSMutex32> mutex;    // 0x84
    OSMutexQueue32 mutex_queue;     // 0x88
    GuestDataPtr32<u8> stack_top;  // 0x90
    GuestDataPtr32<u8> stack_bottom; // 0x94
    u32 stack_warning_offset;  // 0x98
    OSThreadQueue32 join_queue;     // 0x9c
    u8 specific[0x0c];         // 0xa4
    u32 alarm_for_sleep;       // 0xb0
    GuestCodePtr32 destructor;      // 0xb4
    u32 unknown_b8;            // 0xb8
    u32 unknown_bc;            // 0xbc
};

struct OSThreadInfo32 {
    u16 unknown_00;
    u16 unknown_02;
    GuestDataPtr32<OSThread32> thread_04;
    GuestDataPtr32<OSThread32> thread_08;
    GuestCodePtr32 callback_0c;
};

static_assert(sizeof(GuestDataPtr32<u8>) == 4, "guest data pointers must be four bytes");
static_assert(sizeof(GuestCodePtr32) == 4, "guest code addresses must be four bytes");
static_assert(sizeof(OSThreadQueue32) == 0x08, "OSThreadQueue32 must match the DS SDK layout");
static_assert(sizeof(OSMutexQueue32) == 0x08, "OSMutexQueue32 must match the DS SDK layout");
static_assert(sizeof(OSMutex32) == 0x18, "OSMutex32 must match the DS SDK layout");
static_assert(sizeof(OSThread32) == 0xc0, "OSThread32 must match the DS SDK layout");
static_assert(sizeof(OSThreadInfo32) == 0x10, "OSThreadInfo32 must match the DS SDK layout");

static_assert(__builtin___builtin_offsetof(OSThread32, sp) == 0x38, "OSThread32::sp offset changed");
static_assert(__builtin_offsetof(OSThread32, lr) == 0x3c, "OSThread32::lr offset changed");
static_assert(__builtin_offsetof(OSThread32, pc_plus4) == 0x40, "OSThread32::pc_plus4 offset changed");
static_assert(__builtin_offsetof(OSThread32, sp_svc) == 0x44, "OSThread32::sp_svc offset changed");
static_assert(__builtin_offsetof(OSThread32, state) == 0x64, "OSThread32::state offset changed");
static_assert(__builtin_offsetof(OSThread32, next) == 0x68, "OSThread32::next offset changed");
static_assert(__builtin_offsetof(OSThread32, queue) == 0x78, "OSThread32::queue offset changed");
static_assert(__builtin_offsetof(OSThread32, mutex_queue) == 0x88, "OSThread32::mutex_queue offset changed");
static_assert(__builtin_offsetof(OSThread32, join_queue) == 0x9c, "OSThread32::join_queue offset changed");
static_assert(__builtin_offsetof(OSThread32, destructor) == 0xb4, "OSThread32::destructor offset changed");
static_assert(__is_standard_layout(OSThread32), "OSThread32 must have a stable C-like layout");
static_assert(__is_trivially_copyable(OSThread32), "OSThread32 must be serializable as guest bytes");

} // namespace vd::guest::abi32
