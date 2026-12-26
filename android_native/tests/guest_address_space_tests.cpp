#include "guest_address_space.h"

#include <cstdio>

int main() {
    if (!vd::guest::self_test()) {
        std::fputs("guest address-space tests failed\n", stderr);
        return 1;
    }
    std::puts("guest address-space tests passed");
    return 0;
}
