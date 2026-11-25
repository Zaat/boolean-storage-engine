#define _GNU_SOURCE
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#define BLK 4096UL
#define W (BLK/8)
#define BB (BLK*8)
#include "frozen_corpus.h"
#include "run6.h"
#include "v40_pool.h"
/* Screening format only. Length stream is Rice(k), with explicit polarity
 * per run (group=1) or per adjacent opposite-valued pair (group=2).
 * Every pair is an independently valued token, never a global invert flag. */
#define CAP (BB*2)
typedef struct {uint32_t nr,nb;} Head;
typedef struct {uint8_t *p;size_t bit,cap;} Bits;
static void put(Bits*b,unsigned v){ck(b->bit<b->cap,"bit write");b->p[b->bit/8]|=(v&1)<<(b->bit%8);b->bit++;}
static unsigned get(Bits*b){ck(b->bit<b->cap,"bit read");unsigned x=b->p[b->bit/8]>>(b->bit%8)&1;b->bit++;return x;}
static unsigned runs(const uint64_t*p,uint16_t*l,uint8_t*s){size_t i=0;unsigned n=0;while(i<BB){unsigned pol=(p[i/64]>>(i%64))&1;size_t st=i;do{size_t j=i/64;unsigned sh=i%64;uint64_t v=(pol?~p[j]:p[j])>>sh;unsigned r=v?__builtin_ctzll(v):64-sh;i+=r;if(v)break;}while(i<BB);ck(i>st&&i<=BB,"run bounds");l[n]=(uint16_t)(i-st);s[n++]=pol;}return n;}
static size_t enc(const uint64_t*p,uint8_t*out,int k,int group){uint16_t l[BB];uint8_t s[BB];unsigned n=runs(p,l,s);size_t ns=((n+group-1)/group+7)/8;memset(out,0,CAP);uint8_t *sign=out+sizeof(Head);Bits b={sign+ns,0,(CAP-sizeof(Head)-ns)*8};for(unsigned i=0;i<n;i++){if(i%group==0)sign[(i/group)/8]|=s[i]<<((i/group)%8);else ck(s[i]!=s[i-1],"pair alternating");unsigned v=l[i]-1;for(unsigned q=0;q<(v>>k);q++)put(&b,0);put(&b,1);for(int j=0;j<k;j++)put(&b,v>>j);}Head h={n,b.bit};memcpy(out,&h,sizeof h);return sizeof h+ns+(b.bit+7)/8;}
static void dec(const uint8_t*in,size_t n,uint64_t*p,int k,int group){Head h;memcpy(&h,in,sizeof h);ck(h.nr&&h.nr<=BB,"header");unsigned signs=(h.nr+group-1)/group;size_t ns=(signs+7)/8;ck(n==sizeof h+ns+(h.nb+7)/8,"size");const uint8_t *s=in+sizeof h;Bits b={(uint8_t*)s+ns,0,h.nb};memset(p,0,BLK);size_t pos=0;for(unsigned i=0;i<h.nr;i++){unsigned q=0;while(!get(&b)){q++;ck(q<=BB,"quotient");}unsigned v=0;for(int j=0;j<k;j++)v|=get(&b)<<j;size_t l=((size_t)q<<k)+v+1;ck(l<=BB-pos,"length");unsigned pol=((s[(i/group)/8]>>((i/group)%8))&1)^(i%group);if(pol)for(size_t j=pos;j<pos+l;){unsigned sh=j%64;unsigned take=64-sh;if(take>pos+l-j)take=pos+l-j;uint64_t mask=take==64?UINT64_MAX:((UINT64_C(1)<<take)-1);p[j/64]|=mask<<sh;j+=take;}pos+=l;}ck(pos==BB&&b.bit==h.nb,"complete decode");}
static void inv(uint8_t*in,int group){Head h;memcpy(&h,in,sizeof h);unsigned n=(h.nr+group-1)/group;uint8_t*s=in+sizeof h;for(unsigned i=0;i<n/8;i++)s[i]^=255;if(n%8)s[n/8]^=(1U<<(n%8))-1;}
static uint64_t sums[5],blocks;static double times[4];
static void sample(const uint64_t*p){uint64_t a[W],c[W];uint8_t x[CAP],y[CAP];size_t n=run6_encode(p,x,CAP);ck(n,"run6");sums[0]+=((n+7)&~7UL)+16;for(size_t j=0;j<W;j++)c[j]=~p[j];for(int i=0;i<4;i++){int k=3+(i%2),g=1+i/2;double t=now();n=enc(p,x,k,g);dec(x,n,a,k,g);ck(!memcmp(a,p,BLK),"roundtrip");inv(x,g);dec(x,n,a,k,g);ck(!memcmp(a,c,BLK),"physical inverse");size_t m=enc(c,y,k,g);ck(m==n&&!memcmp(x,y,n),"independent complemented encoding");times[i]+=now()-t;sums[i+1]+=((n+7)&~7UL)+16;}blocks++;}
typedef struct {uint64_t magic,bits,block_bytes,count;} Header;
typedef struct {uint64_t off;uint32_t len_mode,cap;} E;
static void stored(const char*path){char side[1024];ck(snprintf(side,sizeof side,"%s.pool",path)<(int)sizeof side,"path");int f=open(path,O_RDONLY),sf=open(side,O_RDONLY);ck(f>=0&&sf>=0,"read only open");Header h;io(f,&h,sizeof h,0,0);ck(h.magic==UINT64_C(0x314b4c4237345653)&&h.block_bytes==BLK&&h.count==h.bits/BB&&h.count>=384,"header");V40Pool pool={calloc(12000,sizeof(V40Entry)),0,12000};ck(pool.a&&v40_load(sf,&pool,h.bits/64),"pool");uint64_t p[W];uint8_t x[BLK+16];size_t groups=h.count/128;size_t targets[3]={0,groups/2,groups-1};for(int g=0;g<3;g++){size_t first=targets[g]*128;for(size_t j=first;j<first+128;j++){E e;io(f,&e,sizeof e,sizeof h+j*sizeof e,0);size_t n=e.len_mode&0xffffff;ck(e.len_mode>>24==3&&n<=sizeof x&&n<=e.cap,"stored RUN6");io(f,x,n,e.off,0);ck(run6_decode(x,n,p),"stored decode");v40_apply(&pool,j*W,p,W);sample(p);}}free(pool.a);close(f);close(sf);}
int main(int argc,char**argv){if(argc>2&&!strcmp(argv[1],"stored")){for(int i=2;i<argc;i++)stored(argv[i]);printf("stored read-only shards=%d groups=%d ",argc-2,(argc-2)*3);}else{ck(argc==3,"seed start");uint64_t seed=strtoull(argv[1],0,0),start=strtoull(argv[2],0,0);uint64_t *p=malloc(GEN_BYTES);ck(p!=NULL,"buffer");for(unsigned g=0;g<32;g++){gen(p,start+g,3,seed);for(unsigned i=0;i<GEN_BYTES/BLK;i++)sample(p+i*W);}free(p);printf("seed=%"PRIu64" first_group=%"PRIu64" groups=32 ",seed,start);}printf("blocks=%"PRIu64" bits=%"PRIu64"\n",blocks,blocks*BB);const char*names[]={"RUN6","Rice3/run","Rice4/run","Rice3/pair","Rice4/pair"};for(int i=0;i<5;i++)printf("%s bytes=%"PRIu64" ratio=%.8f savings=%.6f%% verify_seconds=%.6f\n",names[i],sums[i],(double)sums[i]/(blocks*BLK),100*(1-(double)sums[i]/sums[0]),i?times[i-1]:0);}
