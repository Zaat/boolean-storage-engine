from pathlib import Path
s=Path('bench48.c').read_text()
s=s.replace('#include <immintrin.h>','#include <immintrin.h>\n#include <omp.h>')
s=s.replace('static E *e; static uint8_t *buf,*candidate,*inverse; static uint64_t *plain,*lit,*genbuf,*expected,*invwords;static uint8_t *signbits;static size_t zcap;static ZSTD_CCtx *zc;static ZSTD_DCtx *zd;static V40Pool pool;static uint64_t *flips,*reads;', '''static E *e;
static _Thread_local uint8_t *buf,*candidate,*inverse,*group;
static _Thread_local uint64_t *plain,*lit,*genbuf,*expected,*invwords;
static _Thread_local uint8_t *signbits;
static _Thread_local size_t zcap;
static _Thread_local ZSTD_CCtx *zc;
static _Thread_local ZSTD_DCtx *zd;
static V40Pool pool;static uint64_t *flips,*reads;
static int workers=1;
#define GROUP_N (GEN_BYTES/BLK)
#define GROUP_CAP (GEN_BYTES + GROUP_N*16 + 64)
static void workspace_open(void){
 buf=malloc(BLK+128);zcap=ZSTD_compressBound(BLK);candidate=malloc(zcap);inverse=malloc(zcap);plain=malloc(BLK);lit=malloc(BLK);genbuf=malloc(GEN_BYTES);expected=malloc(BLK);invwords=malloc(BLK);signbits=malloc(MASK+64);group=malloc(GROUP_CAP);zc=ZSTD_createCCtx();zd=ZSTD_createDCtx();ck(buf&&candidate&&inverse&&plain&&lit&&genbuf&&expected&&invwords&&signbits&&group&&zc&&zd,"workspace");
}
static void workspace_close(void){free(buf);free(candidate);free(inverse);free(plain);free(lit);free(genbuf);free(expected);free(invwords);free(signbits);free(group);ZSTD_freeCCtx(zc);ZSTD_freeDCtx(zd);}
static size_t lower_bit(const uint64_t *a,size_t n,uint64_t bit){size_t l=0,h=n;while(l<h){size_t m=l+(h-l)/2;if(a[m]<bit)l=m+1;else h=m;}return l;}
''')
a=s.index('static void verify(');b=s.index('/* Random point I/O benchmark.',a)
s=s[:a]+'''/* Read-only shared index/pool, private codec contexts and buffers. Each
 * generator block has one owner and its original fixed seed boundary. */
static void verify(int f,int profile,uint64_t seed,int inv){
 uint64_t err=0,re=0,rd=0,processed_flips=0,processed_reads=0;double t=now(),pointsec=0;
 #pragma omp parallel num_threads(workers) reduction(+:err,re,rd,processed_flips,processed_reads,pointsec)
 {
  if(omp_get_thread_num()!=0)workspace_open();
  #pragma omp for schedule(static)
  for(size_t g=0;g<CORPUS_BLOCKS;g++){
   size_t first=g*GROUP_N,end=first+GROUP_N;
   size_t k=lower_bit(flips,FLIPS,first*BB),r=lower_bit(reads,READS+FLIPS,first*BB),k0=k,r0=r;
   uint64_t start=e[first].off,span=e[end-1].off+e[end-1].cap-start;
   ck(span<=GROUP_CAP,"group read bounds");io(f,group,span,start,0);rd+=span;
   gen(genbuf,g,profile,seed);
   for(size_t i=first;i<end;i++){
    memcpy(expected,genbuf+(i-first)*W,BLK);if(inv)for(size_t j=0;j<W;j++)expected[j]=~expected[j];
    while(k<FLIPS&&flips[k]/BB==i){size_t l=flips[k++]%BB;expected[l/64]^=UINT64_C(1)<<(l%64);}
    memcpy(buf,group+e[i].off-start,LEN(e[i]));memset(buf+LEN(e[i]),0,64);
    decode_block(e[i],buf,plain);v40_apply(&pool,i*W,plain,W);
    for(size_t j=0;j<W;j++)err+=plain[j]!=expected[j];
    double tr=now();while(r<READS+FLIPS&&reads[r]/BB==i){size_t j=(reads[r++]%BB)/64;re+=point(i,j)!=expected[j];}pointsec+=now()-tr;
   }
   processed_flips+=k-k0;processed_reads+=r-r0;
  }
  if(omp_get_thread_num()!=0)workspace_close();
 }
 printf("verify inv=%d seconds=%.6f point_worker_seconds=%.6f submitted_read=%"PRIu64" errors=%"PRIu64" read_errors=%"PRIu64" flips=%"PRIu64" reads=%"PRIu64"\\n",inv,now()-t,pointsec,rd,err,re,processed_flips,processed_reads);
 ck(!err&&!re&&processed_flips==FLIPS&&processed_reads==READS+FLIPS,"complete verification");
}
''' + s[b:]
# main allocation
start=s.index('e=calloc(NB,sizeof(E));');end=s.index('uint64_t off=sizeof(Header)',start)
s=s[:start]+'''const char *wenv=getenv("V49_WORKERS");if(wenv)workers=atoi(wenv);ck(workers==1||workers==2||workers==4,"worker count");omp_set_dynamic(0);printf("workers=%d\\n",workers);
 e=calloc(NB,sizeof(E));workspace_open();flips=malloc(FLIPS*8);reads=malloc((READS+FLIPS)*8);pool=(V40Pool){calloc(FLIPS,sizeof(V40Entry)),0,FLIPS};ck(e&&flips&&reads&&pool.a,"shared allocation");''' + s[end:]
start=s.index('for(size_t i=0;i<NB;i++){if(i%(GEN_BYTES/BLK)==0)gen(genbuf',s.index('int main('));end=s.index('store_index(f);',start)
s=s[:start]+'''/* Each worker generates and encodes a bounded group. Only ordered
  * commit sets absolute offsets and writes the contiguous physical extent. */
 #pragma omp parallel num_threads(workers) reduction(+:enc)
 {
  if(omp_get_thread_num()!=0)workspace_open();
  #pragma omp for ordered schedule(static,1)
  for(size_t g=0;g<CORPUS_BLOCKS;g++){
   size_t first=g*GROUP_N,span=0;gen(genbuf,g,profile,seed);
   for(size_t j=0;j<GROUP_N;j++){
    double ts=now();E x=choose(genbuf+j*W,span,adaptive);enc+=now()-ts;
    ck(span+x.cap<=GROUP_CAP,"group write bounds");memcpy(group+span,buf,x.cap);e[first+j]=x;span+=x.cap;
   }
   #pragma omp ordered
   {
    for(size_t j=0;j<GROUP_N;j++){E *x=e+first+j;x->off+=off;counts[MODE(*x)]++;lengths+=LEN(*x);padded+=x->cap;}
    io(f,group,span,off,1);off+=span;
   }
  }
  if(omp_get_thread_num()!=0)workspace_close();
 }
 '''+s[end:]
s=s.replace('free(e);free(buf);free(candidate);free(inverse);free(plain);free(lit);free(genbuf);free(expected);free(invwords);free(signbits);free(flips);free(reads);free(pool.a);ZSTD_freeCCtx(zc);ZSTD_freeDCtx(zd);','free(e);workspace_close();free(flips);free(reads);free(pool.a);')
Path('bench49.c').write_text(s)
