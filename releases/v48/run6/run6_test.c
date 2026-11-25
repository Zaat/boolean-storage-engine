#define main bench48_main
#include "bench48.c"
#undef main
#include <assert.h>
int main(void){
    uint64_t p[W],q[W],r[W];uint8_t a[BB],b[BB],c[BB];
    for(unsigned pattern=0;pattern<8;pattern++){
        for(size_t j=0;j<W;j++){
            switch(pattern){case 0:p[j]=0;break;case 1:p[j]=~UINT64_C(0);break;case 2:p[j]=UINT64_C(0xaaaaaaaaaaaaaaaa);break;case 3:p[j]=UINT64_C(0x5555555555555555);break;case 4:p[j]=j%2?0:~UINT64_C(0);break;case 5:p[j]=UINT64_C(0x8000000000000001);break;case 6:p[j]=mix(j);break;default:p[j]=mix(j)&mix(j+W)&mix(j+2*W);}
            r[j]=~p[j];
        }
        size_t n=run6_encode(p,a,sizeof a);assert(n&&run6_decode(a,n,q)&&!memcmp(p,q,BLK));
        size_t m=run6_encode(r,b,sizeof b);assert(m==n);memcpy(c,a,n);
        assert(run6_invert(a,n)&&!memcmp(a,b,n)&&run6_decode(a,n,q)&&!memcmp(r,q,BLK));
        assert(run6_invert(a,n)&&!memcmp(a,c,n));
        assert(!run6_decode(a,n-1,q));assert(!run6_decode(a,n+1,q));
        memset(a,0,4);assert(!run6_decode(a,n,q));assert(!run6_invert(a,n));
        assert(!run6_encode(p,a,4));
    }
    memset(p,0,BLK);size_t n=run6_encode(p,a,sizeof a);assert(n);a[4]&=~31U;assert(!run6_decode(a,n,q));
    V40Entry entries[2];V40Pool pool={entries,0,2};uint64_t value;
    assert(v40_put(&pool,2,1)&&v40_put(&pool,1,4)&&!v40_put(&pool,3,7));
    assert(v40_put(&pool,2,9)&&pool.n==2&&v40_get(&pool,2,&value)&&value==9);
    v40_invert(&pool);assert(v40_get(&pool,2,&value)&&value==~UINT64_C(9));
    puts("PASS: 8 patterns, exact complement encoding, double physical inversion, malformed frame rejection, bounded-pool saturation and repeated update");return 0;
}
