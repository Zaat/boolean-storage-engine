#ifndef V30_INIT_H
#define V30_INIT_H
#include <malloc.h>
// Stream the original disk format without retaining a full in-memory index.
// Payload and index occupy disjoint ranges; a failed initialization is not
// a valid store. The header is written only after all payload/index writes.
// Initialize physical payload and stream index batches to their on-disk
// positions, retaining the same layout as the legacy initializer.
static void stream30(const char *path, uint64_t bytes, int workers) {
    enum { BATCH30 = 128 };
    const size_t chunk = 1UL << 20;
    if (!bytes || bytes % PS || bytes / PS >= (1ULL << 24) || workers < 1 || workers > 4)
        exit(2);
    uint64_t count = bytes / PS, base = PAD(sizeof(Head) + count * sizeof(E));
    uint64_t off = base, at = base, synced = base;
    int fd = open(path, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0)
        die("stream30 open");
    E index[BATCH30];
    size_t sizes[BATCH30];
    uint8_t *encoded = malloc(BATCH30 * STRIDE21), *buf = malloc(chunk + STRIDE21);
    if (!encoded || !buf)
        die("stream30 staging");
    size_t used = 0;
    double t = now();
    for (uint64_t i = 0; i < count; i += BATCH30) {
        size_t n = count - i < BATCH30 ? count - i : BATCH30;
#pragma omp parallel for num_threads(workers) schedule(static)
        for (size_t k = 0; k < n; k++) {
            uint64_t p[W], l[W];
            uint8_t sign[MASK + 64], *b = encoded + k * STRIDE21;
            for (size_t j = 0; j < W; j++)
                p[j] = orig((i + k) * W + j);
            size_t z = encode(p, b, l, sign);
            sizes[k] = z;
            memset(b + z, 0, PAD(z) - z);
        }
        for (size_t k = 0; k < n; k++) {
            size_t cap = PAD(sizes[k]);
            index[k] = (E){off, sizes[k]};
            off += cap;
            memcpy(buf + used, encoded + k * STRIDE21, cap);
            used += cap;
            if (used >= chunk) {
                xwrite(fd, buf, used, at);
                at += used;
                used = 0;
            }
        }
        xwrite(fd, index, n * sizeof(E), sizeof(Head) + i * sizeof(E));
        if (at - synced >= (64UL << 20)) {
            if (fdatasync(fd))
                die("stream30 sync wave");
            posix_fadvise(fd, synced, at - synced, POSIX_FADV_DONTNEED);
            synced = at;
        }
    }
    if (used)
        xwrite(fd, buf, used, at);
    Head h = {MAGIC19, bytes, count};
    xwrite(fd, &h, sizeof(h), 0);
    if (fdatasync(fd))
        die("stream30 sync");
    posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
    struct stat st;
    if (fstat(fd, &st))
        die("stream30 stat");
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    printf(
        "init30 workers=%d bytes=%lu bits=%lu alloc=%lu index=%lu staging=%zu seconds=%.6f peak_RSS_KiB=%ld\n",
        workers, bytes, bytes * 8, st.st_blocks * 512UL, count * sizeof(E),
        BATCH30 * STRIDE21 + chunk + STRIDE21 + sizeof(index) + sizeof(sizes), now() - t,
        ru.ru_maxrss);
    fflush(stdout);
    if (close(fd))
        die("stream30 close");
    free(encoded);
    free(buf);
    malloc_trim(0);
}

// RAM allocation is decided AFTER the disk index is resident and initialization
// staging buffers are gone. Do not count page cache as available memory.
static uint64_t ram_mib30(uint64_t available, uint64_t reserve, uint64_t cap, double ratio) {
    if (available <= reserve || !(ratio > 0 && ratio <= 1.01))
        return 0;
    uint64_t n = (uint64_t)((available - reserve) / (ratio + sizeof(E) / (double)PS) / MIB28);
    return n < cap ? n : cap;
}
static uint64_t replan30(S *d) {
    malloc_trim(0);
    uint64_t max = memcg("memory.max"), cur = memcg("memory.current");
    if (!max || !cur || cur >= max)
        exit(2);
    uint64_t reserve = env28("V28_RAM_RESERVE_MIB", 128) * MIB28;
    if (reserve < 64 * MIB28)
        exit(2);
    // Empirical ratio over the complete initialized disk region; unchanged
    // distribution, same codec, conservative 0.0005 padding as V28.
    double ratio = (double)(d->end - d->base) / d->bytes + .0005;
    uint64_t n = ram_mib30(max - cur, reserve, env28("V28_RAM_CAP_MIB", 262144), ratio);
    printf(
        "replan30 memory_current=%lu memory_limit=%lu reserve=%lu disk_ratio=%.9f ram_mib=%lu bits=%lu\n",
        cur, max, reserve, ratio - .0005, n, (d->bytes + n * MIB28) * 8);
    fflush(stdout);
    if (!n)
        exit(2);
    return n;
}
#endif
