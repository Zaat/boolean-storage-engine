/* Test oracle ONLY. The production-style catalog reader never links this. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include "frozen_corpus.h"
int main(int argc,char **argv){
 const uint64_t total=400002383872ULL;uint64_t *buf=malloc(GEN_BYTES); if(!buf)return 1;
 for(int a=1;a<argc;a++){uint64_t x=strtoull(argv[a],0,10);if(x>=total)return 2; gen(buf,x/(GEN_BYTES*8),3,0);uint64_t local=x%(GEN_BYTES*8);unsigned v=1^((buf[local/64]>>(local%64))&1);for(size_t j=0;j<4000;j++){uint64_t q=mix(j+12354789)%total;if(j==0)q=0;else if(j==1)q=total-1;else if(j==2)q=GEN_BYTES*8-1;else if(j==3)q=GEN_BYTES*8;else if(j==4)q=mix(5+12354789)%total;if(q==x)v^=1;}printf("%llu %u\n",(unsigned long long)x,v);}free(buf);return 0;}
