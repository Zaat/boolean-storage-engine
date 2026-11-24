#define main engine_main
#include "hybrid_v14.c"
#undef main
#include <assert.h>
int main(void){
    limit=4096*100;
    atomic_store(&fileend,4096);
    uint64_t a=v13alloc(4096),b=v13alloc(8192),c=v13alloc(4096);
    assert(a==4096&&b==8192&&c==16384);
    v13release(a,4096);
    v13release(c,4096);
    v13release(b,8192);
    assert(coalesced==2);
    uint64_t d=v13alloc(16384);
    assert(d==a&&fileend==20480);
    v13release(d,16384);
    uint64_t e=v13alloc(4096),f=v13alloc(12288);
    assert(e==a&&f==b&&fileend==20480);
    printf("coalesces=%lu reused_bytes=%lu fileend=%lu errors=0\n",(unsigned long)coalesced,(unsigned long)reused,(unsigned long)fileend);
    return 0;
}
