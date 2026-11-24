#define BLOCK_SHIFT 16
#define main engine_main
#include "hybrid_v18.c"
#undef main
int main(){
    uint64_t *p=aligned_alloc(64,BLK),*lit=aligned_alloc(64,BLK);
    uint8_t *out=malloc(BLK+64),*sign=malloc(MASK+64);
    setenv("V9_ENTROPY","1",1);
    for(size_t i=0;i<W;i++)p[i]=orig(i);
    size_t n=encode(p,out,lit,sign);
    unsigned long total=0;
    for(int j=0;j<6;j++){
        scalar_rank=j%2==0;
        double t=now();
        unsigned long e=0,ck=0;
        for(uint64_t i=0;i<2000000;i++){
            size_t a=mix(i)%(BLK*8);
            unsigned b=encodedbit(out,a);
            e+=b!=((p[a/64]>>(a%64))&1);
            ck+=b;
        }
        double dt=now()-t;
        printf("scalar=%d mode=%u encoded=%zu reads=2000000 seconds=%.6f reads_per_s=%.0f errors=%lu checksum=%lu\n",scalar_rank,((uint32_t*)out)[0],n,dt,2000000/dt,e,ck);
        total+=e;
    }
    return total!=0;
}
