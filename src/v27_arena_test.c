// Repeated growth, shrink, free-space reuse, and complete RAM readback.
#include "v24_core_full.h"
#undef main
#include "v27_ram.h"

int main(void) {
    enum { PAGES = 128, ROUNDS = 40 };
    setenv("V9_ENTROPY", "1", 1);
    S *s = calloc(1, sizeof(*s));
    if (!s)
        die("test store");
    s->fd = -1;
    ram_init_packed(s, PAGES * PS, 0);
    uint64_t *expected = malloc(PAGES * PS);
    if (!expected)
        die("test reference");
    for (uint64_t i = 0; i < PAGES * W; i++)
        expected[i] = orig(i);
    uint64_t peak = 0, checks = 0, relocated = 0;
    for (int round = 0; round < ROUNDS; round++) {
        for (uint64_t k = 0; k < PAGES; k++) {
            uint64_t i = (k * 37 + round) % PAGES;
            uint64_t *p = expected + i * W;
            CSlot *c = slot(s, i);
            uint64_t old = s->e[i].off;
            for (size_t j = 0; j < W; j++)
                p[j] = (round + i) % 3 == 0 ? 0 : mix(i * W + j + (uint64_t)round * 8192);
            memcpy(s->page, p, PS);
            recode(s, c);
            store(s, c);
            relocated += old != s->e[i].off;
            if (s->arena_end > peak)
                peak = s->arena_end;
        }
        if (round % 5 == 4)
            ram_compact(s);
        for (uint64_t i = 0; i < PAGES; i++) {
            uint8_t tmp[PS + 128];
            uint64_t p[W];
            memcpy(tmp, ram_ptr(s, i), s->e[i].n);
            memset(tmp + s->e[i].n, 0, 64);
            decode(tmp, p);
            if (memcmp(p, expected + i * W, PS))
                return 3;
            checks++;
        }
    }
    ram_compact(s);
    if (s->arena_end != s->ram_bytes || s->hn)
        return 3;
    printf(
        "arena_stress rounds=%d page_checks=%lu relocated=%lu peak_arena=%lu final_arena=%lu compactions=%lu reused=%lu errors=0\n",
        ROUNDS, checks, relocated, peak, s->arena_end, s->compacts, s->reused);
    free(expected);
    v19_close(s);
    return 0;
}
