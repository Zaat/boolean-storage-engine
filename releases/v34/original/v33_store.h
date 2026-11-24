#ifndef V33_STORE_H
#define V33_STORE_H

/* Single-owner prototype using the existing packed extent allocator, RAM
 * arena, cache and compaction. New format magic prevents legacy readers from
 * interpreting adaptive payloads. Clean synchronization only, not crash-safe. */
#define V30_COMPACT_ORDER
#include "v24_native.h"
#include "v33_codec.h"
#define MAGIC33 (0x3333434441500000ULL | BLOCK_SHIFT)

static S *a33_open(const char *path, uint64_t bytes, int reopen) {
    if (!bytes || bytes % PS || bytes / PS >= (1ULL << 24))
        exit(2);
    S *s = calloc(1, sizeof(*s));
    if (!s)
        die("adaptive store");
    s->fd = -1;
    s->bytes = bytes;
    s->count = bytes / PS;
    s->e = calloc(s->count, sizeof(E));
    s->cn = 4;
    s->c = calloc(s->cn, sizeof(CSlot));
    if (!s->e || !s->c)
        die("adaptive index");
    for (size_t i = 0; i < s->cn; ++i)
        s->c[i].key = NONE;
    if (!path) {
        if (reopen)
            exit(2);
        s->arena_capacity = bytes + s->count * 24 + (1UL << 20);
        s->ram_arena = mmap(NULL, s->arena_capacity, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (s->ram_arena == MAP_FAILED)
            die("adaptive arena");
        s->ram_count = s->count;
        return s;
    }
    s->fd = open(path, O_RDWR | (reopen ? 0 : O_CREAT | O_EXCL), 0600);
    if (s->fd < 0)
        die("adaptive disk open");
    s->base = PAD(sizeof(Head) + s->count * sizeof(E));
    s->end = s->base;
    if (reopen) {
        Head h;
        nread(s, &h, sizeof h, 0);
        if (h.magic != MAGIC33 || h.bytes != bytes || h.count != s->count)
            exit(2);
        struct stat st;
        if (fstat(s->fd, &st) || (uint64_t)st.st_size < s->base)
            die("adaptive disk stat");
        s->end = st.st_size;
        nread(s, s->e, s->count * sizeof(E), sizeof h);
        layout(s, 0);
    }
    return s;
}

/* Sequential ingestion accepts caller-provided words; the generator belongs
 * to the separate test harness, not to the storage path. */
static void a33_append(S *s, uint64_t i, const uint64_t *p, int adaptive) {
    if (i >= s->count || s->e[i].n || (i && !s->e[i - 1].n))
        exit(2);
    size_t n = a33_encode(p, s->tmp, adaptive), cap = PAD(n);
    memset(s->tmp + n, 0, cap - n);
    if (s->ram_arena) {
        if (cap > s->arena_capacity - s->arena_end)
            exit(2);
        s->e[i] = (E){s->arena_end, n};
        memcpy(ram_ptr(s, i), s->tmp, cap);
        s->arena_end += cap;
        s->ram_bytes += cap;
    } else {
        s->e[i] = (E){s->end, n};
        nwrite(s, s->tmp, cap, s->end);
        s->end += cap;
    }
}

static void a33_sync(S *s) {
    invalidate(s);
    if (s->ram_arena) {
        ram_compact(s);
        return;
    }
    layout(s, 1);
    Head h = {MAGIC33, s->bytes, s->count};
    nwrite(s, &h, sizeof h, 0);
    nwrite(s, s->e, s->count * sizeof(E), sizeof h);
    if (fsync(s->fd))
        die("adaptive sync");
}

static void a33_read_page(S *s, uint64_t i, uint64_t *p) {
    if (i >= s->count)
        exit(2);
    CSlot *c = slot(s, i);
    if (!a33_decode(c->data, c->n, p)) {
        fprintf(stderr, "adaptive decode rejected page %lu\n", i);
        exit(3);
    }
}

static void a33_replace(S *s, uint64_t i, const uint64_t *p, int adaptive) {
    CSlot *c = slot(s, i);
    c->n = a33_encode(p, c->data, adaptive);
    memset(c->data + c->n, 0, 64);
    c->lo = 0;
    c->hi = c->n;
    store(s, c);
}

static unsigned a33_get(S *s, uint64_t bit) {
    if (bit >= s->bytes * 8)
        exit(2);
    a33_read_page(s, bit / (PS * 8), s->page);
    size_t local = bit % (PS * 8);
    return (s->page[local / 64] >> (local % 64)) & 1;
}

static void a33_flip(S *s, uint64_t bit, int adaptive) {
    if (bit >= s->bytes * 8)
        exit(2);
    uint64_t page = bit / (PS * 8), local = bit % (PS * 8);
    a33_read_page(s, page, s->page);
    s->page[local / 64] ^= 1ULL << (local % 64);
    a33_replace(s, page, s->page, adaptive);
}

static void a33_invert(S *s, int adaptive) {
    for (uint64_t i = 0; i < s->count; ++i) {
        a33_read_page(s, i, s->page);
        for (size_t j = 0; j < W; ++j)
            s->page[j] = ~s->page[j];
        a33_replace(s, i, s->page, adaptive);
    }
    a33_sync(s);
}
#endif
