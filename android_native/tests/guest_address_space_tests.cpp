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
    std::puts("guest address-space and DS memory-layout tests passed");
    return 0;
}
