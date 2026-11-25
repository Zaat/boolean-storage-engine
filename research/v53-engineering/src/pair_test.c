#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define BLK 4096UL
#include "pair3.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line=%d case=%u\n",__LINE__,test);return 1;}}while(0)
static uint64_t rng=1;static uint64_t next(void){rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng;}
int main(void){uint64_t raw[BLK/8],copy[BLK/8],inv[BLK/8];uint8_t enc[32768],canon[32768],bad[32768];unsigned test=0;size_t rejects=0, fuzz=0;
for(test=0;test<1200;test++){memset(raw,0,sizeof raw);if(test==1)memset(raw,255,sizeof raw);else if(test==2)for(size_t i=0;i<BLK/8;i++)raw[i]=0xaaaaaaaaaaaaaaaaULL;else if(test==3)raw[0]=1;else if(test==4)raw[BLK/8-1]=1ULL<<63;else if(test>=5){unsigned pol=next()&1,remaining=0;for(size_t i=0;i<PAIR_BITS;i++){if(!remaining){pol^=1;remaining=1+next()%(test%2?128:19);}if(pol)raw[i/64]|=1ULL<<(i%64);remaining--;}}
size_t n=pair3_encode(raw,enc,sizeof enc);CHECK(n&&pair3_decode(enc,n,copy)&&!memcmp(raw,copy,BLK));for(size_t i=0;i<BLK/8;i++)inv[i]=~raw[i];size_t m=pair3_encode(inv,canon,sizeof canon);CHECK(m==n&&pair3_invert(enc,n)&&!memcmp(enc,canon,n)&&pair3_decode(enc,n,copy)&&!memcmp(inv,copy,BLK));CHECK(pair3_invert(enc,n)&&pair3_decode(enc,n,copy)&&!memcmp(raw,copy,BLK));CHECK(!pair3_decode(enc,n-1,copy));rejects++;memcpy(bad,enc,n);memset(bad,255,4);CHECK(!pair3_decode(bad,n,copy));rejects++;memcpy(bad,enc,n);memset(bad,0,n);CHECK(!pair3_decode(bad,n,copy));rejects++;
for(unsigned j=0;j<3;j++){memcpy(bad,enc,n);size_t k=next()%n;bad[k]^=1U<<(next()%8);if(pair3_decode(bad,n,copy)){size_t nn=pair3_encode(copy,canon,sizeof canon);CHECK(nn==n&&!memcmp(canon,bad,n));}fuzz++;}}
printf("PASS cases=%u deterministic_rejects=%zu fuzzed_bit_mutations=%zu\n",test,rejects,fuzz);return 0;}
