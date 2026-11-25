from pathlib import Path
s=Path('bench50.c').read_text()
s=s.replace('#include "frozen_corpus.h"','#define gen gen_orig\n#include "frozen_corpus.h"\n#undef gen\nstatic uint64_t global_group,total_groups;\nstatic size_t corpus_blocks;\nstatic void gen(uint64_t*p,size_t g,int type,uint64_t seed){gen_orig(p,g+global_group,type,seed);}')
a=s.index('#define FLIPS'); b=s.index('#include "run6.h"',a)
s=s[:a]+'''#define MAX_FLIPS 4000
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
'''+s[b:]
s=s.replace('static V40Pool pool;static uint64_t *flips,*reads;', 'static V40Pool pool;static uint64_t *flips,*reads,*extra;')
# fast path with proven lower bound, not corpus-specific selection
s=s.replace('static E choose(const uint64_t*p,uint64_t off,int adaptive){size_t n=encode46', '''static E choose(const uint64_t*p,uint64_t off,int adaptive){
 if(adaptive==2){size_t r=run6_encode(p,candidate,BLK*47/100);if(r){size_t k=0;for(size_t j=0;j<W;j++){k+=p[j]!=0&&p[j]!=UINT64_MAX;if(pad8(r)<16+k*62/8){E x={off,0,pad8(r)};SETLEN(x,r,RUN6);memcpy(buf,candidate,r);memset(buf+r,0,x.cap-r);decode_block(x,buf,plain);ck(!memcmp(plain,p,BLK),"fast roundtrip");return x;}}}}
 size_t n=encode46''')
s=s.replace('q[j].bit=mix(j+0xF5ED2E3)%BITS;', 'q[j].bit=extra[j];').replace('uint64_t bit=mix(j+0xF5ED2E3)%BITS;', 'uint64_t bit=extra[j];')
s=s.replace('reads=%d submitted_read=', 'reads=%zu submitted_read=')
a=s.index('int main('); old=s[a:]; init_a=old.index('uint64_t off='); init_b=old.index('for(size_t j=0;j<FLIPS;j++)flips[j]=mix',init_a)
init=old[init_a:init_b]
# extract existing init code, finish by saving empty pool; stage files opened fresh only during init
s=s[:a]+'''static void queries(void){
 uint64_t base=global_group*GEN_BYTES*8UL,all=total_groups*GEN_BYTES*8UL,stop=base+BITS;
 flips=malloc(MAX_FLIPS*8);reads=malloc((MAX_READS+MAX_FLIPS)*8);extra=malloc(MAX_RANDOM*8);ck(flips&&reads&&extra,"queries");
 for(size_t j=0;j<MAX_FLIPS;j++){uint64_t x=mix(j+12354789)%all;if(j==0)x=0;else if(j==1)x=all-1;else if(j==2)x=GEN_BYTES*8-1;else if(j==3)x=GEN_BYTES*8;else if(j==4)x=mix(5+12354789)%all;if(x>=base&&x<stop)flips[nflip++]=x-base;}
 qsort(flips,nflip,8,cmp);
 for(size_t j=0;j<MAX_READS;j++){uint64_t x=mix(j+89712)%all;if(x>=base&&x<stop)reads[nread++]=x-base;}
 memcpy(reads+nread,flips,nflip*8);qsort(reads,nread+nflip,8,cmp);
 for(size_t j=0;j<MAX_RANDOM;j++){uint64_t x=mix(j+0xF5ED2E3)%all;if(x>=base&&x<stop)extra[nrandom++]=x-base;}
}
int main(int argc,char **argv){
 ck(argc==9,"usage stage first_group groups total_groups profile seed adaptive base");
 const char *stage=argv[1];global_group=strtoull(argv[2],0,0);corpus_blocks=strtoull(argv[3],0,0);total_groups=strtoull(argv[4],0,0);
 int profile=atoi(argv[5]),adaptive=atoi(argv[7]);uint64_t seed=strtoull(argv[6],0,0);
 ck(corpus_blocks>0&&global_group+corpus_blocks<=total_groups&&total_groups<=1000000&&profile>=0&&profile<=5&&!(profile==1&&seed)&&adaptive>=0&&adaptive<=2,"args");
 char side[1024];ck(snprintf(side,sizeof side,"%s.pool",argv[8])<(int)sizeof side,"side path");int fresh=!strcmp(stage,"init");
 int flags=O_RDWR|(fresh?(O_CREAT|O_EXCL):0);int f=open(argv[8],flags,0600),sf=open(side,flags,0600);ck(f>=0&&sf>=0,"backing open");
 const char *wenv=getenv("V49_WORKERS");if(wenv)workers=atoi(wenv);ck(workers==1||workers==2||workers==4,"worker count");omp_set_dynamic(0);
 e=calloc(NB,sizeof(E));workspace_open();queries();pool=(V40Pool){calloc(MAX_FLIPS,sizeof(V40Entry)),0,MAX_FLIPS};ck(e&&pool.a,"shared allocation");
 printf("stage=%s first=%"PRIu64" groups=%zu total=%"PRIu64" workers=%d flips=%zu reads=%zu random=%zu\\n",stage,global_group,corpus_blocks,total_groups,workers,nflip,nread,nrandom);
 if(fresh){
'''+init+'''ck(v40_save(sf,&pool,BITS/64),"empty pool save");
 }else{
 load_index(f);ck(v40_load(sf,&pool,BITS/64),"pool reload");uint64_t initial=alloc(f);
 if(!strcmp(stage,"mutate"))mutate(f,sf);
 else if(!strcmp(stage,"scan0")){verify(f,profile,seed,0);random_reads(f,profile,seed,0);}
 else if(!strcmp(stage,"invert"))invert(f,sf);
 else if(!strcmp(stage,"scan1")){verify(f,profile,seed,1);random_reads(f,profile,seed,1);}
 else ck(0,"stage");ck(alloc(f)==initial,"base allocation growth");
 }
 struct rusage ru;getrusage(RUSAGE_SELF,&ru);printf("PASS stage=%s base_alloc=%"PRIu64" pool_alloc=%"PRIu64" rss_KiB=%ld\\n",stage,alloc(f),alloc(sf),ru.ru_maxrss);ck(!close(f)&&!close(sf),"final close");free(e);workspace_close();free(flips);free(reads);free(extra);free(pool.a);return 0;
}
'''
Path('staged50.c').write_text(s)
