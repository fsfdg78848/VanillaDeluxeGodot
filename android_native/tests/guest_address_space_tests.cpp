#include "ds_memory_bindings.h"
#include "ds_memory_layout.h"
#include "guest_address_space.h"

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
    std::puts("guest address-space, DS layout, and DS memory-binding tests passed");
    return 0;
}
