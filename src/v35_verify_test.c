#define _POSIX_C_SOURCE 200809L
#include "v35_verify_kernel.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static int cmp(const void *a,const void *b){uint64_t x=*(const uint64_t*)a,y=*(const uint64_t*)b;return (x>y)-(x<y);}
__attribute__((noinline)) static uint64_t baseline(const uint64_t*p,size_t n,uint64_t base,const uint64_t*f,size_t m,size_t*k,int inv){uint64_t e=0;size_t i=*k;for(size_t j=0;j<n;j++){uint64_t w=base+j,x=v35_expected(w);if(inv)x=~x;while(i<m&&f[i]/64==w){x^=UINT64_C(1)<<(f[i]%64);i++;}e+=p[j]!=x;}*k=i;return e;}
__attribute__((noinline)) static uint64_t candidate(const uint64_t*p,size_t n,uint64_t base,const uint64_t*f,size_t m,size_t*k,int inv){return v35_verify_words(p,n,base,f,m,k,inv);}
int main(void){const size_t n=(128UL<<20)/8,m=4000;const uint64_t base=UINT64_C(5000000000);uint64_t *p=malloc(n*8),*f=malloc(m*8);if(!p||!f)return 2;for(size_t i=0;i<m;i++)f[i]=base*64+(i*UINT64_C(11400714819323198485)%(n*64));f[0]=base*64;f[1]=(base+n)*64-1;f[2]=f[3];qsort(f,m,8,cmp);for(size_t i=0;i<n;i++)p[i]=v35_expected(base+i);for(size_t i=0;i<m;i++)p[f[i]/64-base]^=UINT64_C(1)<<(f[i]%64);for(int inv=0;inv<2;inv++){if(inv)for(size_t i=0;i<n;i++)p[i]=~p[i];for(int t=0;t<6;t++){for(int z=0;z<2;z++){int method=(t+z)%2;size_t k=0;double st=now();uint64_t e=method?candidate(p,n,base,f,m,&k,inv):baseline(p,n,base,f,m,&k,inv);double dt=now()-st;printf("inv=%d trial=%d method=%s sec=%.6f errors=%lu consumed=%zu\n",inv,t,method?"simd":"scalar",dt,e,k);if(e||k!=m)return 3;}}p[0]^=1;p[7]^=4;p[n-1]^=2;size_t k=0;if(candidate(p,n,base,f,m,&k,inv)!=3||k!=m)return 4;p[0]^=1;p[7]^=4;p[n-1]^=2;}for(size_t len=0;len<33;len++){size_t k=0;uint64_t small[33];for(size_t j=0;j<len;j++)small[j]=v35_expected(base+j);if(candidate(small,len,base,NULL,0,&k,0)||k)return 5;}puts("PASS: full word comparison, duplicates, endpoints, inversion, corruption detection, short tails");free(p);free(f);return 0;}
