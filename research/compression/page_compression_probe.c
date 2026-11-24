/* Userspace 4 KiB page compression proxy, not a CRAM implementation.
 * The benchmark generator initializes data only; decompression is independent. */
#define BLOCK_SHIFT 15
#define main old_main
#include "hybrid_v18.c"
#undef main
#include <lz4.h>
#include <zstd.h>

int main(void) {
    enum { PAGE = 4096, BLOCKS = 4096 };
    static uint64_t raw[W], literals[W];
    static _Alignas(8) uint8_t encoded[BLK+128], signs[MASK+64];
    static uint8_t pending[PAGE], lz[LZ4_COMPRESSBOUND(PAGE)], z[PAGE+256], back[PAGE];
    size_t used=0, encoded_bytes=0, pages=0, lz_bytes=0, z_bytes=0, errors=0, lz_gain=0,z_gain=0;
    setenv("V9_ENTROPY", "1", 1);
    for (size_t i=0;i<BLOCKS;++i) {
        for (size_t j=0;j<W;++j) raw[j]=orig(i*W+j);
        size_t n=encode(raw,encoded,literals,signs);
        size_t extent=(n+7)&~(size_t)7;
        memset(encoded+n,0,extent-n);
        encoded_bytes+=extent;
        for(size_t off=0;off<extent;) {
            size_t take=PAGE-used<extent-off?PAGE-used:extent-off;
            memcpy(pending+used,encoded+off,take); used+=take; off+=take;
            if(used!=PAGE) continue;
            int l=LZ4_compress_default((const char *)pending,(char *)lz,PAGE,sizeof(lz));
            size_t k=ZSTD_compress(z,sizeof(z),pending,PAGE,1);
            if(l<=0||ZSTD_isError(k)) return 2;
            if(LZ4_decompress_safe((const char *)lz,(char *)back,l,PAGE)!=PAGE||memcmp(back,pending,PAGE)) ++errors;
            if(ZSTD_decompress(back,PAGE,z,k)!=PAGE||memcmp(back,pending,PAGE)) ++errors;
            lz_bytes+=l<PAGE?(size_t)l:PAGE; z_bytes+=k<PAGE?k:PAGE;
            lz_gain+=l<PAGE; z_gain+=k<PAGE; ++pages; used=0;
        }
    }
    lz_bytes+=used; z_bytes+=used;
    printf("logical_bytes=%zu encoded_bytes=%zu complete_4KiB_pages=%zu trailing_bytes=%zu lz4_bytes_raw_fallback=%zu zstd1_bytes_raw_fallback=%zu lz4_smaller_pages=%zu zstd_smaller_pages=%zu errors=%zu\n",(size_t)BLOCKS*BLK,encoded_bytes,pages,used,lz_bytes,z_bytes,lz_gain,z_gain,errors);
    return errors!=0;
}
