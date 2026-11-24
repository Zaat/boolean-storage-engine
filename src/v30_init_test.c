#define V30_NO_MAIN
#include "v30_hybrid.c"
#include <assert.h>

int main(int argc, char **argv) {
    if (argc != 3)
        return 2;
    setenv("V9_ENTROPY", "1", 1);
    uint64_t bytes = 32ULL << 20;
    stream21(argv[1], bytes, 4);
    stream30(argv[2], bytes, 4);
    S *a = v19_open(argv[1], bytes, 0, 65536);
    S *b = v19_open(argv[2], bytes, 0, 65536);
    assert(a && b && a->end == b->end && a->count == b->count);
    uint8_t x[65536], y[65536];
    for (uint64_t off = 0; off < a->end;) {
        size_t n = a->end - off < sizeof(x) ? a->end - off : sizeof(x);
        nread(a, x, n, off);
        nread(b, y, n, off);
        assert(!memcmp(x, y, n));
        off += n;
    }
    printf("init_equivalence bytes=%lu blocks=%lu errors=0\n", a->end, a->count);
    v19_close(a);
    v19_close(b);

    // Full-width offsets, deliberately unsorted, tied offsets use page ID.
    E entries[] = {
        {(1ULL << 42) + 128, 16}, {32, 16}, {(1ULL << 47) + 8, 16}, {32, 16}, {1ULL << 40, 16}};
    S fake = {0};
    fake.e = entries;
    Order30 order[] = {0, 1, 2, 3, 4};
    ORDER_SORT(order, 5, &fake);
    Order30 expected[] = {1, 3, 4, 0, 2};
    assert(sizeof(Order30) == 4 && !memcmp(order, expected, sizeof(order)));

    uint64_t cases = 0;
    for (uint64_t avail = 64; avail <= 8192; avail *= 2) {
        for (uint64_t reserve = 64; reserve <= 512; reserve *= 2) {
            for (uint64_t cap = 16; cap <= 16384; cap *= 4) {
                uint64_t n = ram_mib30(avail * MIB28, reserve * MIB28, cap, .764);
                assert(n <= cap);
                if (n)
                    assert(n * MIB28 * (.764 + sizeof(E) / (double)PS) + reserve * MIB28 <=
                           avail * MIB28);
                else
                    assert(avail <= reserve);
                cases++;
            }
        }
    }
    assert(!ram_mib30(128 * MIB28, 64 * MIB28, 100, 0));
    assert(!ram_mib30(128 * MIB28, 64 * MIB28, 100, 1.1));
    printf("compact_order bytes=%zu cases=5 replan_cases=%lu boundary_cases=2 errors=0\n",
           sizeof(Order30), cases);
    return 0;
}
