#ifndef V27_RAM_H
#define V27_RAM_H

// Anonymous mapping reserves virtual space only. Physical pages are committed
// by copying real compressed data. The 8-byte index is authoritative; no
// separate pointer table or per-page malloc metadata is required.
static void ram_init_packed(S *r, uint64_t bytes, uint64_t baseword) {
    r->bytes = bytes;
    r->count = bytes / PS;
    if (bytes > (1ULL << 47) || r->count >= (1ULL << 24))
        exit(2);
    r->e = calloc(r->count, sizeof(E));
    r->cn = PS >= 524288 ? 1 : 16;
    r->c = calloc(r->cn, sizeof(CSlot));
    if (!r->e || !r->c)
        die("RAM index");
    for (size_t j = 0; j < r->cn; j++)
        r->c[j].key = NONE;
    // Worst-case raw payload plus bounded append headroom. Not claimed as RAM.
    r->arena_capacity = bytes + r->count * 24 + (1UL << 20);
    r->ram_arena =
        mmap(NULL, r->arena_capacity, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (r->ram_arena == MAP_FAILED)
        die("RAM arena mmap");
#if BLOCK_SHIFT >= 16
    /* Request THP for this arena only. Linux may fall back to 4 KiB pages. */
    int huge = madvise(r->ram_arena, r->arena_capacity, MADV_HUGEPAGE);
    printf("ram arena hugepage advice=%d\n", huge);
#endif
    enum { RAM_BATCH27 = (PS >= 524288 ? 1 : PS >= 65536 ? 8 : 256) };
    uint8_t *encoded = malloc(RAM_BATCH27 * (PS + 128));
    if (!encoded)
        die("RAM staging");
    double t = now();
    for (uint64_t i = 0; i < r->count; i += RAM_BATCH27) {
        size_t n = r->count - i < RAM_BATCH27 ? r->count - i : RAM_BATCH27;
#if BLOCK_SHIFT >= 16
        uint64_t limit = memcg("memory.max"), cur = memcg("memory.current");
        if (limit && (cur >= limit || limit - cur < (12UL << 20))) {
            fprintf(stderr,
                    "RAM ingestion headroom guard: current=%lu limit=%lu block=%lu payload=%lu\n",
                    cur, limit, i, r->arena_end);
            FILE *stats = fopen("/sys/fs/cgroup/memory.stat", "r");
            if (stats) {
                char line[256];
                while (fgets(line, sizeof line, stats))
                    fputs(line, stderr);
                fclose(stats);
            }
            exit(2);
        }
#endif
#pragma omp parallel for num_threads(PS >= 524288 ? 1 : 4) schedule(static)
        for (size_t k = 0; k < n; k++) {
            uint64_t p[W], l[W];
            uint8_t sign[MASK + 64];
            for (size_t j = 0; j < W; j++)
                p[j] = orig(baseword + (i + k) * W + j);
            size_t z = encode(p, encoded + k * (PS + 128), l, sign);
            r->e[i + k].n = z;
        }
        for (size_t k = 0; k < n; k++) {
            E *e = r->e + i + k;
            e->off = r->arena_end;
            r->arena_end += CAP(e);
            if (r->arena_end > r->arena_capacity - 64)
                exit(2);
        }
#pragma omp parallel for num_threads(PS >= 524288 ? 1 : 4) schedule(static)
        for (size_t k = 0; k < n; k++) {
            E *e = r->e + i + k;
            memcpy(ram_ptr(r, i + k), encoded + k * (PS + 128), e->n);
            memset(ram_ptr(r, i + k) + e->n, 0, CAP(e) - e->n);
        }
    }
    free(encoded);
    r->ram_count = r->count;
    r->ram_bytes = r->arena_end;
    printf(
        "ram_init_packed logical=%lu payload=%lu arena_virtual=%lu index=%lu seconds=%.6f cgroup=%lu\n",
        bytes, r->ram_bytes, r->arena_capacity, r->count * sizeof(E), now() - t,
        memcg("memory.current"));
    fflush(stdout);
}
#endif
