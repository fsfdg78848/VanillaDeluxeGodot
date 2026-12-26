#include "types.h"
#include "thread_scheduler_2.h"
#include "guest_thread_abi32.h"

static_assert(sizeof(void *) == 4, "this probe must compile for the original 32-bit pointer ABI");
static_assert(sizeof(u8) == 1 && sizeof(u16) == 2 && sizeof(u32) == 4 && sizeof(u64) == 8,
              "fixed-width game scalar sizes changed");
static_assert(__alignof__(u64) == 4 && __alignof__(s64) == 4,
              "the original game ABI aligns 64-bit scalar aliases to four bytes");

static_assert(sizeof(OSThreadQueue) == 0x08, "OSThreadQueue 32-bit layout changed");
static_assert(__builtin_offsetof(OSThreadQueue, mHead) == 0x00, "OSThreadQueue::mHead offset changed");
static_assert(__builtin_offsetof(OSThreadQueue, mTail) == 0x04, "OSThreadQueue::mTail offset changed");
static_assert(sizeof(OSMutex) == 0x18, "OSMutex 32-bit layout changed");
static_assert(sizeof(OSThread) == 0xc0, "OSThread 32-bit layout changed");
static_assert(__builtin_offsetof(OSThread, mSp) == 0x38, "OSThread::mSp offset changed");
static_assert(__builtin_offsetof(OSThread, mLr) == 0x3c, "OSThread::mLr offset changed");
static_assert(__builtin_offsetof(OSThread, mPcPlus4) == 0x40, "OSThread::mPcPlus4 offset changed");
static_assert(__builtin_offsetof(OSThread, mSpSvc) == 0x44, "OSThread::mSpSvc offset changed");
static_assert(__builtin_offsetof(OSThread, mState) == 0x64, "OSThread::mState offset changed");
static_assert(__builtin_offsetof(OSThread, mNext) == 0x68, "OSThread::mNext offset changed");
static_assert(__builtin_offsetof(OSThread, mDestructor) == 0xb4, "OSThread::mDestructor offset changed");
static_assert(sizeof(OSThreadInfo) == 0x10, "OSThreadInfo 32-bit layout changed");

using vd::guest::abi32::OSThread32;

static_assert(sizeof(OSThread32) == sizeof(OSThread), "guest OSThread mirror must match the i686 SDK size");
static_assert(__builtin_offsetof(OSThread32, sp) == __builtin_offsetof(OSThread, mSp), "guest SP offset differs from SDK");
static_assert(__builtin_offsetof(OSThread32, lr) == __builtin_offsetof(OSThread, mLr), "guest LR offset differs from SDK");
static_assert(__builtin_offsetof(OSThread32, pc_plus4) == __builtin_offsetof(OSThread, mPcPlus4), "guest PC offset differs from SDK");
static_assert(__builtin_offsetof(OSThread32, sp_svc) == __builtin_offsetof(OSThread, mSpSvc), "guest SVC SP offset differs from SDK");
static_assert(__builtin_offsetof(OSThread32, state) == __builtin_offsetof(OSThread, mState), "guest state offset differs from SDK");
static_assert(__builtin_offsetof(OSThread32, destructor) == __builtin_offsetof(OSThread, mDestructor), "guest destructor offset differs from SDK");
