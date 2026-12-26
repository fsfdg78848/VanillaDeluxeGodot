#include "types.h"
#include "thread_scheduler_2.h"
#include "guest_thread_abi32.h"

static_assert(sizeof(void *) == 8, "this probe must compile for ARM64");
static_assert(sizeof(u32) == 4 && sizeof(u64) == 8,
              "fixed-width game scalar sizes changed");
static_assert(__alignof__(u64) == 4 && __alignof__(s64) == 4,
              "game scalar alignment attributes must survive the ARM64 compiler");

static_assert(sizeof(OSThreadQueue) == 0x10,
              "ARM64 host pointer width should be reflected in this native structure");
static_assert(__builtin_offsetof(OSThread, mSp) == 0x38,
              "the scalar prefix of OSThread should remain unchanged");
static_assert(__builtin_offsetof(OSThread, mLr) == 0x40,
              "ARM64 function pointers must not be mistaken for 32-bit game pointers");
static_assert(__builtin_offsetof(OSThread, mPcPlus4) >= 0x48,
              "ARM64 OSThread layout should expose the pointer-width shift");
static_assert(sizeof(OSThread) > 0xc0,
              "the unchanged source OSThread must not be treated as 32-bit ABI compatible");
static_assert(sizeof(OSThreadInfo) > 0x10,
              "pointer-bearing OSThreadInfo must report its ARM64 layout");

using vd::guest::abi32::OSThread32;

static_assert(sizeof(OSThread32) == 0xc0,
              "guest OSThread mirror must remain the 32-bit SDK size on ARM64");
static_assert(sizeof(OSThread32) != sizeof(OSThread),
              "guest memory layout must not collapse into the ARM64 native scheduler layout");
static_assert(__builtin_offsetof(OSThread32, sp) == 0x38,
              "guest stack pointer offset must remain fixed on ARM64");
static_assert(__builtin_offsetof(OSThread32, lr) == 0x3c,
              "guest link-register address must remain a 32-bit field on ARM64");
static_assert(__builtin_offsetof(OSThread32, destructor) == 0xb4,
              "guest destructor address offset must remain fixed on ARM64");
