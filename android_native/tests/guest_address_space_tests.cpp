#include "ds_memory_bindings.h"
#include "ds_memory_layout.h"
#include "guest_address_space.h"
#include "guest_ptr32.h"
#include "guest_thread_abi32.h"

#include <cstdio>

int main() {
    if (!vd::guest::self_test()) {
        std::fputs("guest address-space tests failed\n", stderr);
        return 1;
    }
    if (!vd::ds::self_test()) {
        std::fputs("DS memory-layout tests failed\n", stderr);
        return 2;
    }
    if (!vd::ds::bindings_self_test()) {
        std::fputs("DS memory-binding tests failed\n", stderr);
        return 3;
    }
    // Address zero is both a conventional null encoding and a valid DS
    // low-memory address when an explicit mapping exists. Test resolution,
    // not just the numeric zero flag.
    alignas(4) uint8_t low_memory[16]{};
    vd::guest::AddressSpace zero_space;
    if (!zero_space.map(0, low_memory, sizeof(low_memory), true)) {
        std::fputs("guest zero-address mapping setup failed\\n", stderr);
        return 4;
    }
    vd::guest::GuestPtr32<uint8_t> zero_pointer{0};
    if (!zero_pointer.is_null() || zero_pointer.get(zero_space) != low_memory) {
        std::fputs("guest zero-address resolution test failed\\n", stderr);
        return 5;
    }
    if (sizeof(vd::guest::abi32::OSThread32) != 0xc0 ||
        sizeof(vd::guest::abi32::OSThreadInfo32) != 0x10 ||
        sizeof(vd::guest::GuestCodePtr32) != 4) {
        std::fputs("guest thread ABI mirror test failed\\n", stderr);
        return 6;
    }
    std::puts("guest address-space, DS layout/bindings, and 32-bit thread ABI tests passed");
    return 0;
}
