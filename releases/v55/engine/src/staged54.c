#define _GNU_SOURCE
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/resource.h>
#include <zstd.h>
#include <immintrin.h>
#include <omp.h>
#include "scalar46.h"
#include "point_native.h"
#include "legacy_guard.h"
#include "v40_mutation.h"
#define gen gen_orig
#include "frozen_corpus.h"
#undef gen
static uint64_t global_group,total_groups,previous_groups,previous2_groups,previous3_groups;
static int start_inv;
static uint64_t magic;
static int scan_history;
static size_t corpus_blocks;
static void gen(uint64_t*p,size_t g,int type,uint64_t seed){gen_orig(p,g+global_group,type,seed);}
#define MAX_FLIPS 4000
#define MAX_READS 48000
#define MAX_RANDOM 4096
static size_t nflip,nread,nrandom;
#define FLIPS nflip
#define READS nread
#define RANDOM_READS nrandom
#define BB (BLK*8UL)
#define CORPUS_BLOCKS corpus_blocks
#define BITS (CORPUS_BLOCKS*GEN_BYTES*8UL)
#define NB (BITS/BB)
#include "run6.h"
#include "pair3.h"
#include "golomb11.h"
enum {LEGACY, RAW, ZSTD, RUN6, PAIR3, G11, Q4, Q32};
typedef struct {uint64_t off;uint32_t len_mode,cap;} E;
_Static_assert(sizeof(E)==16,"extent size");
typedef struct {uint64_t magic,bits,block_bytes,count;} Header;
#define MAGIC52 UINT64_C(0x314b4c4237345653)
#define MAGIC53 UINT64_C(0x314b4c4233355653)
#define MAGIC54 UINT64_C(0x314b4c4234355653)
#define MAGICQ4 UINT64_C(0x314b4c4236515653)
#define MAGICQ32 UINT64_C(0x314b4c4237515653)
#define MAGIC magic
static int compact_magic(uint64_t m){return m==MAGIC54||m==MAGICQ4||m==MAGICQ32;}
static unsigned maxmode(uint64_t m){return m==MAGICQ32?Q32:m==MAGICQ4?Q4:m==MAGIC54?G11:m==MAGIC53?PAIR3:RUN6;}
#define LEN(e) ((e).len_mode & 0xffffffU)
#define MODE(e) ((e).len_mode >> 24)
#define SETLEN(e,n,m) ((e).len_mode=(uint32_t)(n)|((uint32_t)(m)<<24))
typedef struct{uint32_t off,meta;} E8;
_Static_assert(sizeof(E8)==8,"compact disk extent");
static size_t index_width(void){return compact_magic(MAGIC)?sizeof(E8):sizeof(E);}
static uint64_t index_end(void){return sizeof(Header)+NB*index_width();}
static int pack8(E x,E8*out){unsigned len=LEN(x),mode=MODE(x);if(x.off>UINT32_MAX||!len||len>BLK+16||x.cap<len||x.cap>BLK+16||(x.cap&7)||mode>Q32||x.off+x.cap>UINT64_C(4294967296))return 0;out->off=(uint32_t)x.off;out->meta=len|((x.cap/8)<<13)|(mode<<23);return 1;}
static int unpack8(E8 x,E*out){if(x.meta>>26)return 0;E y={x.off,0,((x.meta>>13)&1023)*8};SETLEN(y,x.meta&8191,(x.meta>>23)&7);E8 check;if(!pack8(y,&check)||check.meta!=x.meta)return 0;*out=y;return 1;}

static _Thread_local uint8_t *buf,*candidate,*inverse,*group;
static _Thread_local uint64_t *plain,*lit,*genbuf,*expected,*invwords;
static _Thread_local uint8_t *signbits;
static _Thread_local size_t zcap;
static _Thread_local ZSTD_CCtx *zc;
static _Thread_local ZSTD_DCtx *zd;
static V40Pool pool;static uint64_t *flips,*reads,*extra;
static int workers=1;
/* Used only by relocation fallback when ZSTD orientation geometry differs. */
static _Thread_local int avoid_zstd;
#define WINDOW (16UL*1024*1024)
static void release_cache(int f,uint64_t begin,uint64_t end,int dirty){
 if(dirty)ck(!fdatasync(f),"bounded sync");
 uint64_t a=(begin+4095)&~4095ULL,b=end&~4095ULL;
 if(b>a){int rc=posix_fadvise(f,a,b-a,POSIX_FADV_DONTNEED);ck(!rc,"cache advisory");}
}

#define GROUP_N (GEN_BYTES/BLK)
#define GROUP_CAP (GEN_BYTES + GROUP_N*16 + 64)
static void workspace_open(void){
 buf=malloc(BLK+128);zcap=ZSTD_compressBound(BLK);candidate=malloc(zcap);inverse=malloc(zcap);plain=malloc(BLK);lit=malloc(BLK);genbuf=malloc(GEN_BYTES);expected=malloc(BLK);invwords=malloc(BLK);signbits=malloc(MASK+64);group=malloc(GROUP_CAP);zc=ZSTD_createCCtx();zd=ZSTD_createDCtx();ck(buf&&candidate&&inverse&&plain&&lit&&genbuf&&expected&&invwords&&signbits&&group&&zc&&zd,"workspace");
}
static void workspace_close(void){free(buf);free(candidate);free(inverse);free(plain);free(lit);free(genbuf);free(expected);free(invwords);free(signbits);free(group);ZSTD_freeCCtx(zc);ZSTD_freeDCtx(zd);}
static size_t lower_bit(const uint64_t *a,size_t n,uint64_t bit){size_t l=0,h=n;while(l<h){size_t m=l+(h-l)/2;if(a[m]<bit)l=m+1;else h=m;}return l;}

static size_t compress_z(void *dest,const uint64_t *p){size_t n=ZSTD_compressCCtx(zc,dest,zcap,p,BLK,1);ck(!ZSTD_isError(n),"zstd encode");return n;}
static void valid_extent(E x,uint64_t file_size){ck(x.off>=index_end()&&x.off<=file_size&&x.cap<=file_size-x.off&&LEN(x)>0&&LEN(x)<=x.cap&&x.cap<=BLK+16&&MODE(x)<=maxmode(MAGIC)&&x.cap%8==0,"extent bounds");if(MODE(x)==RAW)ck(LEN(x)==BLK,"raw length");}
#include "resident_index54.h"
static void decode_block(E x,const uint8_t *b,uint64_t *p){if(MODE(x)==RAW)memcpy(p,b,BLK);else if(MODE(x)==ZSTD){size_t n=ZSTD_decompressDCtx(zd,p,BLK,b,LEN(x));ck(n==BLK,"zstd decode");}else if(MODE(x)==RUN6)ck(run6_decode(b,LEN(x),p),"run6 decode");else if(MODE(x)==PAIR3)ck(pair3_decode(b,LEN(x),p),"pair3 decode");else if(MODE(x)==G11)ck(golomb11_decode(b,LEN(x),p),"golomb11 decode");else if(MODE(x)==Q4)ck(q4_decode(b,LEN(x),p),"q4 decode");else if(MODE(x)==Q32)ck(g11_group_decode(b,LEN(x),p,32),"q32 decode");else{ck(legacy_valid(b,LEN(x)),"legacy format");decode46(b,p);}}
/* Compressed frames must fit in both actual value orientations. Reserve the
 * larger aligned length; do not persist a complement or lazy inversion flag. */
static E choose52(const uint64_t*p,uint64_t off,int adaptive){
 if(adaptive==2){size_t r=run6_encode(p,candidate,BLK*47/100);if(r){size_t k=0;for(size_t j=0;j<W;j++){k+=p[j]!=0&&p[j]!=UINT64_MAX;if(pad8(r)<16+k*62/8){E x={off,0,pad8(r)};SETLEN(x,r,RUN6);memcpy(buf,candidate,r);memset(buf+r,0,x.cap-r);decode_block(x,buf,plain);ck(!memcmp(plain,p,BLK),"fast roundtrip");return x;}}}}
 size_t n=encode46(p,buf,lit,signbits);E x={off,0,pad8(n)};SETLEN(x,n,LEGACY);if(adaptive){if(BLK<x.cap){memcpy(buf,p,BLK);x.cap=BLK;SETLEN(x,BLK,RAW);}size_t r=adaptive==2?run6_encode(p,candidate,BLK*47/100):0;if(r && pad8(r)<x.cap){memcpy(buf,candidate,r);x.cap=pad8(r);SETLEN(x,r,RUN6);}else if(!avoid_zstd){size_t a=compress_z(candidate,p);if(pad8(a)<x.cap){for(size_t j=0;j<W;j++)invwords[j]=~p[j];size_t b=compress_z(inverse,invwords);size_t cap=pad8(a>b?a:b);if(cap<x.cap){memcpy(buf,candidate,a);x.cap=cap;SETLEN(x,a,ZSTD);}}}}memset(buf+LEN(x),0,x.cap-LEN(x));decode_block(x,buf,plain);ck(!memcmp(plain,p,BLK),"encode roundtrip");return x;}
static E choose53(const uint64_t*p,uint64_t off,int adaptive){
 /* Exact fast-choice shortcut: original choose52 returns RUN6 under its
    stated cap and literal lower-bound guard. Select PAIR3 only when strictly
    smaller than that proven choice. Otherwise retain original selection. */
 if(adaptive==3){size_t r=0,n=pair3_encode_stats(p,candidate,BLK*47/100,&r);
   if(n&&r<=BLK*47/100&&pad8(n)<pad8(r)){size_t k=0;for(size_t j=0;j<W;j++)k+=p[j]!=0&&p[j]!=UINT64_MAX;
     if(pad8(r)<16+k*62/8){E x={off,0,pad8(n)};SETLEN(x,n,PAIR3);memcpy(buf,candidate,n);memset(buf+n,0,x.cap-n);ck(pair3_decode(buf,n,plain)&&!memcmp(plain,p,BLK),"pair fast roundtrip");return x;}}}
 E x=choose52(p,off,adaptive==3?2:adaptive);
 if(adaptive==3){size_t n=pair3_encode(p,candidate,x.cap);if(n&&pad8(n)<x.cap){x.cap=pad8(n);SETLEN(x,n,PAIR3);memcpy(buf,candidate,n);memset(buf+n,0,x.cap-n);ck(pair3_decode(buf,n,plain)&&!memcmp(plain,p,BLK),"pair roundtrip");}}
 return x;
}
static E choose(const uint64_t*p,uint64_t off,int adaptive){
 if(adaptive!=5&&adaptive!=6&&adaptive!=7)return choose53(p,off,adaptive==4?3:adaptive);
 unsigned width=adaptive==7?32:adaptive==6?4:2, codec=adaptive==7?Q32:adaptive==6?Q4:G11;
 size_t r=0,n=g11_group_encode(p,candidate,BLK*47/100,&r,width);
 if(n&&r<=BLK*47/100&&pad8(n)<pad8(r)){size_t k=0;for(size_t j=0;j<W;j++)k+=p[j]!=0&&p[j]!=UINT64_MAX;
 if(pad8(r)<16+k*62/8){E x={off,0,pad8(n)};SETLEN(x,n,codec);memcpy(buf,candidate,n);memset(buf+n,0,x.cap-n);ck(g11_group_decode(buf,n,plain,width)&&!memcmp(p,plain,BLK),"g11 fast roundtrip");return x;}}
 E x=choose53(p,off,3);n=g11_group_encode(p,candidate,x.cap,NULL,width);if(n&&pad8(n)<x.cap){x.cap=pad8(n);SETLEN(x,n,codec);memcpy(buf,candidate,n);memset(buf+n,0,x.cap-n);ck(g11_group_decode(buf,n,plain,width)&&!memcmp(p,plain,BLK),"g11 fallback roundtrip");}return x;
}
static E read_block(int f,size_t i){E x=resident_get(i);io(f,buf,LEN(x),x.off,0);memset(buf+LEN(x),0,64);if(MODE(x)==LEGACY)ck(legacy_valid(buf,LEN(x)),"legacy point format");return x;}
static uint64_t point(size_t i,size_t j){uint64_t v;if(v40_get(&pool,i*W+j,&v))return v;if(MODE(resident_get(i))==RAW)return ld64(buf+8*j);if(MODE(resident_get(i))==LEGACY)return v40_word(buf,j);return plain[j];}
static void mutate(int f,int sf){size_t k=0,direct=0;uint64_t rd=0,wr=0;double t=now();while(k<FLIPS){size_t i=flips[k]/BB;E x=read_block(f,i);rd+=LEN(x);if(MODE(x)==ZSTD||MODE(x)==RUN6||MODE(x)==PAIR3||MODE(x)==G11||MODE(x)==Q4||MODE(x)==Q32)decode_block(x,buf,plain);while(k<FLIPS&&flips[k]/BB==i){size_t l=flips[k++]%BB,j=l/64,off=0;uint64_t value;int result;if(MODE(x)==LEGACY)result=v40_flip(&pool,buf,i*W,l,&off);else if(v40_get(&pool,i*W+j,&value))result=v40_put(&pool,i*W+j,value^(UINT64_C(1)<<(l%64)))?2:0;else if(MODE(x)==RAW){off=l/8;buf[off]^=1U<<(l%8);result=1;}else result=v40_put(&pool,i*W+j,plain[j]^(UINT64_C(1)<<(l%64)))?2:0;ck(result,"bounded pool");if(result==1){ck(off<LEN(x),"mutation bounds");io(f,buf+off,1,x.off+off,1);direct++;wr++;}}}ck(!fdatasync(f)&&v40_save(sf,&pool,BITS/64),"mutation sync");printf("mutate seconds=%.6f direct=%zu records=%zu base_read=%"PRIu64" base_write=%"PRIu64" pool_alloc=%"PRIu64"\n",now()-t,direct,pool.n,rd,wr,alloc(sf));}
/* Read-only shared index/pool, private codec contexts and buffers. Each
 * generator block has one owner and its original fixed seed boundary. */
static void verify(int f,int profile,uint64_t seed,int inv){
 uint64_t err=0,re=0,rd=0,processed_flips=0,processed_reads=0;double t=now(),pointsec=0;
 #pragma omp parallel num_threads(workers) reduction(+:err,re,rd,processed_flips,processed_reads,pointsec)
 {
  if(omp_get_thread_num()!=0)workspace_open();
  uint64_t lo=0,hi=0;
  #pragma omp for schedule(static)
  for(size_t g=0;g<CORPUS_BLOCKS;g++){
   size_t first=g*GROUP_N,end=first+GROUP_N;
   size_t k=lower_bit(flips,FLIPS,first*BB),r=lower_bit(reads,READS+FLIPS,first*BB),k0=k,r0=r;
   uint64_t start=resident_get(first).off,span=resident_get(end-1).off+resident_get(end-1).cap-start;
   ck(span<=GROUP_CAP,"group read bounds");io(f,group,span,start,0);rd+=span;
   gen(genbuf,g,profile,seed);
   for(size_t i=first;i<end;i++){
    memcpy(expected,genbuf+(i-first)*W,BLK);if(inv)for(size_t j=0;j<W;j++)expected[j]=~expected[j];
    while(k<FLIPS&&flips[k]/BB==i){size_t l=flips[k++]%BB;expected[l/64]^=UINT64_C(1)<<(l%64);}
    E x=resident_get(i);memcpy(buf,group+x.off-start,LEN(x));memset(buf+LEN(x),0,64);
    decode_block(x,buf,plain);v40_apply(&pool,i*W,plain,W);
    for(size_t j=0;j<W;j++)err+=plain[j]!=expected[j];
    double tr=now();while(r<READS+FLIPS&&reads[r]/BB==i){size_t j=(reads[r++]%BB)/64;re+=point(i,j)!=expected[j];}pointsec+=now()-tr;
   }
   processed_flips+=k-k0;processed_reads+=r-r0;
   if(!hi)lo=start;hi=start+span;if(hi-lo>=WINDOW){release_cache(f,lo,hi,0);hi=0;}
  }
  if(hi)release_cache(f,lo,hi,0);
  if(omp_get_thread_num()!=0)workspace_close();
 }
 printf("verify inv=%d seconds=%.6f point_worker_seconds=%.6f submitted_read=%"PRIu64" errors=%"PRIu64" read_errors=%"PRIu64" flips=%"PRIu64" reads=%"PRIu64"\n",inv,now()-t,pointsec,rd,err,re,processed_flips,processed_reads);
 ck(!err&&!re&&processed_flips==FLIPS&&processed_reads==READS+FLIPS,"complete verification");
}
/* Random point I/O benchmark. Oracle generated separately once in sorted order;
 * query pass never consults generator. Every request starts without a decoded
 * block cache; filesystem page cache is not disabled. */
static void random_reads(int f,int profile,uint64_t seed,int inv){typedef struct {uint64_t bit,word;uint32_t pos;} Query;Query *q=calloc(RANDOM_READS,sizeof(*q));uint64_t *want=malloc(RANDOM_READS*8);ck(q&&want,"query allocation");for(size_t j=0;j<RANDOM_READS;j++){q[j].bit=extra[j];q[j].pos=j;}/* small sorted oracle indices */for(size_t i=1;i<RANDOM_READS;i++){Query x=q[i];size_t j=i;while(j&&q[j-1].bit>x.bit){q[j]=q[j-1];j--;}q[j]=x;}size_t last=SIZE_MAX;for(size_t j=0;j<RANDOM_READS;j++){uint64_t w=q[j].bit/64;size_t g=w/GEN_WORDS;if(g!=last){gen(genbuf,g,profile,seed);last=g;}uint64_t v=genbuf[w%GEN_WORDS];if(inv)v=~v;size_t lo=0,hi=FLIPS;while(lo<hi){size_t m=(lo+hi)/2;if(flips[m]/64<w)lo=m+1;else hi=m;}while(lo<FLIPS&&flips[lo]/64==w)v^=UINT64_C(1)<<(flips[lo++]%64);want[q[j].pos]=v;}uint64_t err=0,rd=0;double t=now();for(size_t j=0;j<RANDOM_READS;j++){uint64_t bit=extra[j];size_t i=bit/BB,w=(bit%BB)/64;uint64_t v;if(!v40_get(&pool,i*W+w,&v)){E x=read_block(f,i);rd+=LEN(x);if(MODE(x)==ZSTD||MODE(x)==RUN6||MODE(x)==PAIR3||MODE(x)==G11||MODE(x)==Q4||MODE(x)==Q32)decode_block(x,buf,plain);v=point(i,w);}err+=v!=want[j];}printf("random inv=%d seconds=%.6f reads=%zu submitted_read=%"PRIu64" errors=%"PRIu64"\n",inv,now()-t,RANDOM_READS,rd,err);ck(!err,"random words");free(q);free(want);}
static void invert(int f,int sf){double t=now();uint64_t wr=0;
 #pragma omp parallel num_threads(workers) reduction(+:wr)
 {
  if(omp_get_thread_num()!=0)workspace_open();
  uint64_t lo=0,hi=0;
  #pragma omp for schedule(static)
  for(size_t g=0;g<CORPUS_BLOCKS;g++){
   size_t first=g*GROUP_N,end=first+GROUP_N;uint64_t start=resident_get(first).off,span=resident_get(end-1).off+resident_get(end-1).cap-start;
   ck(span<=GROUP_CAP,"inverse group bounds");io(f,group,span,start,0);
   for(size_t i=first;i<end;i++){
    E entry=resident_get(i),*x=&entry;memcpy(buf,group+x->off-start,LEN(*x));memset(buf+LEN(*x),0,64);
    if(MODE(*x)==RAW){for(size_t j=0;j<W;j++)st64(buf+8*j,~ld64(buf+8*j));}
    else if(MODE(*x)==LEGACY){ck(legacy_valid(buf,LEN(*x)),"legacy inverse format");ck(invert46(buf)==LEN(*x),"legacy inverse length");}
    else if(MODE(*x)==RUN6){ck(run6_decode(buf,LEN(*x),plain),"run6 inverse format");ck(run6_invert(buf,LEN(*x)),"run6 inverse");}
    else if(MODE(*x)==PAIR3)ck(pair3_invert(buf,LEN(*x)),"pair inverse");
    else if(MODE(*x)==G11)ck(golomb11_invert(buf,LEN(*x)),"g11 inverse");
    else if(MODE(*x)==Q4)ck(q4_invert(buf,LEN(*x)),"q4 inverse");
    else if(MODE(*x)==Q32)ck(g11_group_invert(buf,LEN(*x),32),"q32 inverse");
    else{decode_block(*x,buf,plain);for(size_t j=0;j<W;j++)plain[j]=~plain[j];size_t n=compress_z(candidate,plain);ck(n<=x->cap,"inverse reserve");memcpy(buf,candidate,n);SETLEN(*x,n,ZSTD);}
    memset(buf+LEN(*x),0,x->cap-LEN(*x));memcpy(group+x->off-start,buf,x->cap);resident_set(i,*x);
   }
   io(f,group,span,start,1);wr+=span;if(!hi)lo=start;hi=start+span;if(hi-lo>=WINDOW){release_cache(f,lo,hi,1);hi=0;}
  }
  if(hi)release_cache(f,lo,hi,1);
  if(omp_get_thread_num()!=0)workspace_close();
 }
 v40_invert(&pool);resident_store(f);ck(!fdatasync(f)&&v40_save(sf,&pool,BITS/64),"inverse sync");release_cache(f,0,index_end(),0);printf("invert seconds=%.6f submitted_write=%"PRIu64"\n",now()-t,wr);}
static void queries(void){
 uint64_t base=global_group*GEN_BYTES*8UL,all=total_groups*GEN_BYTES*8UL,stop=base+BITS;
 flips=malloc(4*MAX_FLIPS*8);reads=malloc((MAX_READS+4*MAX_FLIPS)*8);extra=malloc(MAX_RANDOM*8);ck(flips&&reads&&extra,"queries");
 for(size_t j=0;j<MAX_FLIPS;j++){uint64_t x=mix(j+12354789)%all;if(j==0)x=0;else if(j==1)x=all-1;else if(j==2)x=GEN_BYTES*8-1;else if(j==3)x=GEN_BYTES*8;else if(j==4)x=mix(5+12354789)%all;if(x>=base&&x<stop)flips[nflip++]=x-base;}
 /* Verification history only: previous checkpoint had already applied these flips.
    Mutation stage must apply only the new 4000 global requests. */
 if(scan_history)for(int h=0;h<3;h++){uint64_t old=(h==2?previous3_groups:h==1?previous2_groups:previous_groups)*GEN_BYTES*8UL;if(!old)continue;
 for(size_t j=0;j<MAX_FLIPS;j++){uint64_t x=mix(j+12354789)%old;if(j==0)x=0;else if(j==1)x=old-1;else if(j==2)x=GEN_BYTES*8-1;else if(j==3)x=GEN_BYTES*8;else if(j==4)x=mix(5+12354789)%old;if(x>=base&&x<stop)flips[nflip++]=x-base;}}
 if(getenv("V52_UNMUTATED")){ck(scan_history&&!previous_groups&&!previous2_groups&&!previous3_groups,"unmutated read-only preflight");nflip=0;}
 qsort(flips,nflip,8,cmp);
 for(size_t j=0;j<MAX_READS;j++){uint64_t x=mix(j+89712)%all;if(x>=base&&x<stop)reads[nread++]=x-base;}
 memcpy(reads+nread,flips,nflip*8);qsort(reads,nread+nflip,8,cmp);
 for(size_t j=0;j<MAX_RANDOM;j++){uint64_t x=mix(j+0xF5ED2E3)%all;if(x>=base&&x<stop)extra[nrandom++]=x-base;}
}
int main(int argc,char **argv){
 ck(argc==9,"usage stage first_group groups total_groups profile seed adaptive base");
 const char *stage=argv[1]; const char *pg=getenv("V52_PREV1"),*pg2=getenv("V52_PREV2"),*pg3=getenv("V53_PREV3"),*si=getenv("V52_START_INV"); previous_groups=pg?strtoull(pg,0,0):0;previous2_groups=pg2?strtoull(pg2,0,0):0;previous3_groups=pg3?strtoull(pg3,0,0):0;start_inv=si?atoi(si):0;ck(start_inv==0||start_inv==1,"orientation"); scan_history=!strcmp(stage,"scan0")||!strcmp(stage,"scan1");global_group=strtoull(argv[2],0,0);corpus_blocks=strtoull(argv[3],0,0);total_groups=strtoull(argv[4],0,0);
 int profile=atoi(argv[5]),adaptive=atoi(argv[7]);uint64_t seed=strtoull(argv[6],0,0);
 ck(corpus_blocks>0&&global_group+corpus_blocks<=total_groups&&total_groups<=1000000&&profile>=0&&profile<=5&&!(profile==1&&seed)&&adaptive>=0&&adaptive<=7,"args");
 magic=adaptive==7?MAGICQ32:adaptive==6?MAGICQ4:adaptive>=4?MAGIC54:adaptive==3?MAGIC53:MAGIC52;
 ck(!compact_magic(MAGIC)||(BLK==4096&&corpus_blocks<=8000&&index_end()+corpus_blocks*(uint64_t)GROUP_CAP<=UINT64_C(4294967296)),"compact shard worst-case bound");
 char side[1024];ck(snprintf(side,sizeof side,"%s.pool",argv[8])<(int)sizeof side,"side path");int fresh=!strcmp(stage,"init");
 ck(previous_groups<=total_groups && previous2_groups<=total_groups && previous3_groups<=total_groups && (!previous3_groups||previous2_groups<=previous3_groups) && (!previous2_groups||previous_groups<=previous2_groups) && (!fresh||global_group>=(previous3_groups?previous3_groups:previous2_groups?previous2_groups:previous_groups)),"checkpoint range");
 const char *pool_path=side;
#ifdef QUALIFY_POOL_OVERRIDE
 /* Read-only independent qualification of authoritative directory pool.
  * Never used by normal engine binaries, no adopted-store legacy writes. */
 const char *override=getenv("BSE_VERIFY_POOL");
 ck(scan_history&&override&&*override,"qualification read-only scan and pool required");
 pool_path=override;
#endif
 int flags=(scan_history?O_RDONLY:O_RDWR)|(fresh?(O_CREAT|O_EXCL):0);int f=open(argv[8],flags,0600),sf=open(pool_path,flags,0600);ck(f>=0&&sf>=0,"backing open");
 ck(!posix_fadvise(f,0,0,POSIX_FADV_RANDOM),"disable readahead"); const char *wenv=getenv("V49_WORKERS");if(wenv)workers=atoi(wenv);ck(workers==1||workers==2||workers==4,"worker count");omp_set_dynamic(0);
 resident_allocate();workspace_open();queries();pool=(V40Pool){calloc(4*MAX_FLIPS,sizeof(V40Entry)),0,4*MAX_FLIPS};ck(resident_index&&pool.a,"shared allocation");
 printf("stage=%s first=%"PRIu64" groups=%zu total=%"PRIu64" workers=%d flips=%zu reads=%zu random=%zu\n",stage,global_group,corpus_blocks,total_groups,workers,nflip,nread,nrandom);
 if(fresh){
uint64_t off=index_end(),counts[8]={0},lengths=0,padded=0;double t=now(),enc=0;uint64_t committed_start=off;/* Each worker generates and encodes a bounded group. Only ordered
  * commit sets absolute offsets and writes the contiguous physical extent. */
 #pragma omp parallel num_threads(workers) reduction(+:enc)
 {
  if(omp_get_thread_num()!=0)workspace_open();
  #pragma omp for ordered schedule(static,1)
  for(size_t g=0;g<CORPUS_BLOCKS;g++){
   size_t first=g*GROUP_N,span=0;gen(genbuf,g,profile,seed);
   if(start_inv)for(size_t j=0;j<GEN_WORDS;j++)genbuf[j]=~genbuf[j];
   for(size_t j=0;j<GROUP_N;j++){
    double ts=now();E x=choose(genbuf+j*W,span,adaptive);enc+=now()-ts;
    ck(span+x.cap<=GROUP_CAP,"group write bounds");memcpy(group+span,buf,x.cap);resident_set(first+j,x);span+=x.cap;
   }
   #pragma omp ordered
   {
    for(size_t j=0;j<GROUP_N;j++){E x=resident_get(first+j);x.off+=off;counts[MODE(x)]++;lengths+=LEN(x);padded+=x.cap;resident_set(first+j,x);}
    io(f,group,span,off,1);off+=span;if(off-committed_start>=WINDOW){release_cache(f,committed_start,off,1);committed_start=off;}
   }
  }
  if(omp_get_thread_num()!=0)workspace_close();
 }
 resident_store(f);ck(!fdatasync(f),"initial sync");release_cache(f,committed_start,off,0);release_cache(f,0,index_end(),0);uint64_t initial=alloc(f);printf("init profile=%d seed=%016"PRIx64" block=%lu adaptive=%d bits=%lu frames=%lu length=%"PRIu64" padded=%"PRIu64" index=%lu base_alloc=%"PRIu64" modes=%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64" seconds=%.6f encode_check=%.6f\n",profile,seed,BLK,adaptive,BITS,NB,lengths,padded,index_end(),initial,counts[0],counts[1],counts[2],counts[3],counts[4],counts[5],counts[6],counts[7],now()-t,enc);ck(v40_save(sf,&pool,BITS/64),"empty pool save");
 }else{
 resident_load(f);ck(v40_load(sf,&pool,BITS/64),"pool reload");uint64_t initial=alloc(f);
 if(!strcmp(stage,"mutate"))mutate(f,sf);
 else if(!strcmp(stage,"scan0")){verify(f,profile,seed,start_inv);random_reads(f,profile,seed,start_inv);}
 else if(!strcmp(stage,"invert"))invert(f,sf);
 else if(!strcmp(stage,"scan1")){verify(f,profile,seed,!start_inv);random_reads(f,profile,seed,!start_inv);}
 else ck(0,"stage");ck(alloc(f)==initial,"base allocation growth");
 }
 struct rusage ru;getrusage(RUSAGE_SELF,&ru);printf("PASS stage=%s base_alloc=%"PRIu64" pool_alloc=%"PRIu64" rss_KiB=%ld\n",stage,alloc(f),alloc(sf),ru.ru_maxrss);release_cache(f,0,lseek(f,0,SEEK_END),0);ck(!close(f)&&!close(sf),"final close");resident_close();workspace_close();free(flips);free(reads);free(extra);free(pool.a);return 0;
}
