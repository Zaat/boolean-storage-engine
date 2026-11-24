#define V28_NO_MAIN
#include "v28_hybrid.c"
#include <assert.h>
int main(void) {
    const double ratio = .7641;
    uint64_t checked = 0;
    for (uint64_t d = 64; d <= 32768; d *= 2) {
        for (uint64_t r = 128; r <= 8192; r *= 2) {
            for (uint64_t cap = 16; cap <= 65536; cap *= 4) {
                Plan28 p = plan28(d * MIB28, r * MIB28, 128 * MIB28, 64 * MIB28, cap, ratio);
                if (p.disk_mib && p.ram_mib) {
                    double disk_est = p.disk_mib * MIB28 * (ratio + sizeof(E) / (double)PS);
                    double ram_est = p.ram_mib * MIB28 * (ratio + sizeof(E) / (double)PS) +
                                     p.disk_mib * MIB28 / PS * sizeof(E);
                    assert(p.disk_mib <= cap);
                    assert(disk_est + 64 * MIB28 <= d * MIB28);
                    assert(ram_est + 128 * MIB28 <= r * MIB28);
                }
                checked++;
            }
        }
    }
    assert(!plan28(64 * MIB28, 1024 * MIB28, 128 * MIB28, 64 * MIB28, 1024, ratio).disk_mib);
    assert(!plan28(1024 * MIB28, 128 * MIB28, 128 * MIB28, 64 * MIB28, 1024, ratio).disk_mib);
    assert(!plan28(1024 * MIB28, 1024 * MIB28, 128 * MIB28, 64 * MIB28, 1024, 0).disk_mib);
    assert(queue_for_headroom28(0) == 16);
    assert(queue_for_headroom28(32 * MIB28 - 1) == 16);
    assert(queue_for_headroom28(32 * MIB28) == 32);
    assert(queue_for_headroom28(64 * MIB28) == 64);
    assert(queue_for_headroom28(96 * MIB28) == 128);
    printf("budget cases=%lu boundary_cases=3 queue_cases=5 errors=0\n", checked);
}
