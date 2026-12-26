#include "android_runtime_adapter.h"
#include "host_fiber_runtime.h"
#include "portable_state_snapshot.h"

#include <cstdio>

int main() {
    if (!vd::runtime::fiber_runtime_self_test()) {
        std::fputs("ARM64/x86-64 fiber runtime self-test failed\n", stderr);
        return 1;
    }
    if (!vd::state::snapshot_self_test()) {
        std::fputs("portable state snapshot self-test failed\n", stderr);
        return 2;
    }
    if (!vd::runtime::runtime_adapter_self_test()) {
        std::fputs("Android input/audio adapter self-test failed\n", stderr);
        return 3;
    }
    std::puts("Phase 8 fiber, Phase 9 portable snapshot, and Phase 10 runtime adapter tests passed");
    return 0;
}
