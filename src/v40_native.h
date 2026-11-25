#ifndef V40_NATIVE_H
#define V40_NATIVE_H
#include "v40_mutation.h"
/* Experimental single-owner benchmark adapter. Only the V40 wrapper may
 * interpret its base + mandatory sidecar; legacy v19_read is not pool-aware.
 * Clean-close persistence only. Never use as a crash-atomic store. */
enum { V40_LIMIT = 4000 };
static V40Entry v40_de[V40_LIMIT], v40_re[V40_LIMIT];
static V40Pool v40_dp = {v40_de,0,V40_LIMIT}, v40_rp = {v40_re,0,V40_LIMIT};
static char *v40_path;
static int v40_fd = -1;
static void v40_create_sidecar(const char *path) {
    size_t n = strlen(path) + 6;
    v40_path = malloc(n);
    if (!v40_path) die("V40 sidecar path");
    snprintf(v40_path,n,"%s.pool",path);
    v40_fd = open(v40_path,O_CREAT|O_EXCL|O_RDWR,0600);
    if (v40_fd < 0) die("V40 fresh sidecar");
}
static void v40_commit(S *d) {
    if (fdatasync(d->fd) || !v40_save(v40_fd,&v40_dp,d->bytes/8))
        die("V40 clean sync");
}
static void v40_reopen_pool(S *d) {
    if (close(v40_fd)) die("V40 sidecar close");
    v40_fd = open(v40_path,O_RDWR);
    if (v40_fd < 0 || !v40_load(v40_fd,&v40_dp,d->bytes/8))
        die("V40 mandatory sidecar missing or invalid");
}
static void v40_write_tier(S *s, V40Pool *pool, uint64_t *bits, size_t n, int disk) {
    qsort(bits,n,sizeof(*bits),cmp64);
    invalidate(s);
    size_t j = 0;
    while (j < n) {
        uint64_t i = bits[j]/(PS*8);
        if (i >= s->count) exit(2);
        E e = s->e[i];
        uint8_t *p = disk ? s->tmp : ram_ptr(s,i);
        if (disk) nread(s,p,e.n,e.off);
        while (j < n && bits[j]/(PS*8) == i) {
            size_t off = 0, local = bits[j++]%(PS*8);
            int rc = v40_flip(pool,p,i*W,local,&off);
            if (!rc) {
                fprintf(stderr,"V40 pool exhausted; no unchecked relocation allowed\n");
                exit(2);
            }
            if (rc == 1) {
                if (off >= e.n) exit(3);
                if (disk) nwrite(s,p+off,1,e.off+off);
                s->direct++;
            } else s->fallback++;
        }
    }
}
static void v40_check_mutated(S *d,S *r,uint64_t *bits,size_t n,int inv) {
    qsort(bits,n,sizeof(*bits),cmp64);
    size_t j = 0;
    uint64_t last = UINT64_MAX;
    uint8_t *p = NULL;
    while (j < n) {
        uint64_t word = bits[j]/64, block = word/W;
        int disk = block < d->count;
        S *s = disk ? d : r;
        uint64_t localblock = disk ? block : block-d->count;
        V40Pool *pool = disk ? &v40_dp : &v40_rp;
        if (localblock >= s->count) exit(3);
        if (last != block) {
            if (disk) {
                E e = d->e[localblock];
                nread(d,d->tmp,e.n,e.off);
                p = d->tmp;
            } else p = ram_ptr(r,localblock);
            last = block;
        }
        uint64_t want = orig(word);
        if (inv) want = ~want;
        do {
            want ^= UINT64_C(1)<<(bits[j++]%64);
        } while (j<n && bits[j]/64==word);
        if (v40_read_word(pool,p,localblock*W,word%W) != want) exit(3);
    }
    printf("V40 changed-word reads inv=%d flips=%zu errors=0\n",inv,n);
}
static void v40_finish(S *d) {
    struct stat st;
    if (fstat(v40_fd,&st)) die("V40 sidecar stat");
    printf("V40 pool disk_entries=%zu ram_entries=%zu sidecar_alloc=%lu reserved_ram=%zu\n",
        v40_dp.n,v40_rp.n,st.st_blocks*512UL,sizeof(v40_de)+sizeof(v40_re));
    (void)d;
    if (close(v40_fd)) die("V40 sidecar final close");
    free(v40_path);
}
#endif
