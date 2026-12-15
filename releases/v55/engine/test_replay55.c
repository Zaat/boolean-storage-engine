#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "replay55.c"
static uint32_t rng=0x1149u;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void put(unsigned char *p,uint32_t n){for(int i=0;i<4;i++)p[i]=n>>(8*i);}
int main(void){unsigned char raw[8192],cur[4096],b[4096],a[4096];size_t pos;
 for(unsigned t=0;t<4096;t++){
  size_t n=1+next()%4096,lo=next()%n,z=1+next()%(n-lo);for(size_t i=0;i<n;i++)cur[i]=(unsigned char)next();
  put(raw,lo);put(raw+4,z);for(size_t i=0;i<z;i++){raw[8+i]=cur[lo+i];raw[8+z+i]=(unsigned char)~cur[lo+i];if(next()&1)cur[lo+i]=raw[8+z+i];}
  assert(replay55_spans(raw,sizeof raw,0,8+2*z,cur,n,1,b,a,&pos)&&pos==8+2*z);
  for(size_t i=0;i<n;i++){if(i<lo||i>=lo+z)assert(b[i]==cur[i]&&a[i]==cur[i]);else assert(b[i]==raw[8+i-lo]&&a[i]==raw[8+z+i-lo]);}
  assert(!replay55_spans(raw,sizeof raw,0,7+2*z,cur,n,1,b,a,&pos));cur[lo]=raw[8]^1;assert(!replay55_spans(raw,sizeof raw,0,8+2*z,cur,n,1,b,a,&pos));
  put(raw,UINT32_MAX);assert(!replay55_spans(raw,sizeof raw,0,8+2*z,cur,n,1,b,a,&pos));
  assert(!replay55_spans(raw,sizeof raw,8+2*z,0,cur,n,1,b,a,&pos));
 }
 printf("PASS 4096 valid/torn, 16384 invalid geometry/backing cases\n");return 0;}
