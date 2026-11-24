#ifndef V28_BUDGET_H
#define V28_BUDGET_H
// Estimate only: sample physical codec sizes, retain space for mutation and I/O.
// All claimed storage is subsequently materialized and verified by the engine.
#define MIB28 (1ULL << 20)
typedef struct {
    uint64_t disk_mib, ram_mib;
} Plan28;
static uint64_t env28(const char *name, uint64_t fallback) {
    const char *s = getenv(name);
    if (!s)
        return fallback;
    char *end;
    errno = 0;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno || *end || !*s || *s == '-' || v > (1ULL << 30))
        exit(2);
    return v;
}
// Startup estimate, not a hard allocation guarantee. Reserve metadata and
// operational headroom before converting backing bytes to logical capacity.
static Plan28 plan28(uint64_t disk, uint64_t ram, uint64_t memory_reserve, uint64_t disk_reserve,
                     uint64_t cap, double ratio) {
    // Disk index exists in RAM too. Leave reserves for transient work, page growth,
    // kernel accounting and dirty windows. MiB granularity intentionally rounds down.
    Plan28 p = {0, 0};
    if (disk <= disk_reserve || ram <= memory_reserve || ratio <= 0 || ratio > 1.01)
        return p;
    p.disk_mib = (uint64_t)((disk - disk_reserve) / (ratio + sizeof(E) / (double)PS) / MIB28);
    if (p.disk_mib > cap)
        p.disk_mib = cap;
    uint64_t index = p.disk_mib * MIB28 / PS * sizeof(E);
    if (ram <= memory_reserve + index)
        return (Plan28){0, 0};
    p.ram_mib =
        (uint64_t)((ram - memory_reserve - index) / (ratio + sizeof(E) / (double)PS) / MIB28);
    return p;
}
static Plan28 auto28(const char *path) {
    // Path must be a fresh file; stat its parent filesystem.
    char *parent = strdup(path);
    if (!parent)
        die("plan path");
    char *slash = strrchr(parent, '/');
    if (!slash) {
        free(parent);
        parent = strdup(".");
    } else if (slash == parent)
        slash[1] = 0;
    else
        *slash = 0;
    struct statvfs fs;
    if (!parent || statvfs(parent, &fs))
        die("plan statvfs");
    free(parent);
    uint64_t disk = (uint64_t)fs.f_bavail * fs.f_frsize;
    uint64_t max = memcg("memory.max"), cur = memcg("memory.current");
    if (!max || !cur || cur >= max) {
        fprintf(stderr, "auto requires finite cgroup headroom\n");
        exit(2);
    }
    enum { SAMPLE28 = 2048 };
    uint64_t sum = 0;
#pragma omp parallel for num_threads(4) reduction(+ : sum)
    for (uint64_t i = 0; i < SAMPLE28; i++) {
        uint64_t p[W], lit[W];
        uint8_t b[PS + 128], sign[MASK + 64];
        uint64_t base = (mix(i + 80912) % (1ULL << 23)) * W;
        for (size_t j = 0; j < W; j++)
            p[j] = orig(base + j);
        sum += PAD(encode(p, b, lit, sign));
    }
    double ratio = (double)sum / (SAMPLE28 * (double)PS), padded = ratio + 0.0005;
    // Read headroom again after sampling created OpenMP workers.
    cur = memcg("memory.current");
    uint64_t mr = env28("V28_RAM_RESERVE_MIB", 128) * MIB28;
    uint64_t dr = env28("V28_DISK_RESERVE_MIB", 64) * MIB28;
    if (mr < 64 * MIB28 || dr < 32 * MIB28 || cur >= max)
        exit(2);
    uint64_t cap = env28("V28_DISK_CAP_MIB", 262144);
    Plan28 p = plan28(disk, max - cur, mr, dr, cap, padded);
    uint64_t rc = env28("V28_RAM_CAP_MIB", 262144);
    if (p.ram_mib > rc)
        p.ram_mib = rc;
    printf(
        "plan28 disk_free=%lu memory_current=%lu memory_limit=%lu sample_ratio=%.9f planning_ratio=%.9f disk_reserve=%lu ram_reserve=%lu disk_mib=%lu ram_mib=%lu bits=%lu\n",
        disk, cur, max, ratio, padded, dr, mr, p.disk_mib, p.ram_mib,
        (p.disk_mib + p.ram_mib) * MIB28 * 8);
    fflush(stdout);
    if (!p.disk_mib || !p.ram_mib)
        exit(2);
    return p;
}
static int queue_for_headroom28(uint64_t free) {
    if (free < 32 * MIB28)
        return 16;
    if (free < 64 * MIB28)
        return 32;
    if (free < 96 * MIB28)
        return 64;
    return 128;
}
static int queue28(void) {
    uint64_t max = memcg("memory.max"), cur = memcg("memory.current");
    if (!max || !cur)
        return 128;
    return queue_for_headroom28(max > cur ? max - cur : 0);
}
#endif
