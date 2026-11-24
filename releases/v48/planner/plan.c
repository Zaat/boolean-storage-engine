#define _GNU_SOURCE
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <sys/resource.h>
#include <malloc.h>
#include <time.h>
#include <immintrin.h>
#define WORDS 65536ULL
#define BLOCK_BITS (WORDS*64)
#define MIB (1ULL<<20)
#define POOL_RAM 128000ULL
#define POOL_DISK 65536ULL
#define HEADER 24ULL
#define IDX 8ULL
#define WORK (16*MIB)
#define ROUND4K(n) (((n)+4095)&~4095ULL)
static uint64_t readnum(const char*name){char path[256];snprintf(path,sizeof path,"/sys/fs/cgroup/%s",name);FILE*f=fopen(path,"r");if(!f)return 0;uint64_t n=0;int r=fscanf(f,"%"SCNu64,&n);fclose(f);return r==1?n:0;}
static size_t extent(uint64_t block){
 const __m512i lanes=_mm512_setr_epi64(0,1,2,3,4,5,6,7),c1=_mm512_set1_epi64(UINT64_C(0x9e3779b97f4a7c15)),c2=_mm512_set1_epi64(UINT64_C(0xbf58476d1ce4e5b9)),c3=_mm512_set1_epi64(UINT64_C(0x94d049bb133111eb)),mask=_mm512_set1_epi64(3),zero=_mm512_setzero_si512();
 size_t u=0;for(size_t j=0;j<WORDS;j+=8){__m512i x=_mm512_add_epi64(_mm512_add_epi64(_mm512_set1_epi64(block*WORDS+j),lanes),c1);x=_mm512_mullo_epi64(_mm512_xor_si512(x,_mm512_srli_epi64(x,30)),c2);x=_mm512_mullo_epi64(_mm512_xor_si512(x,_mm512_srli_epi64(x,27)),c3);x=_mm512_xor_si512(x,_mm512_srli_epi64(x,31));u+=__builtin_popcount((unsigned)_mm512_cmpeq_epi64_mask(_mm512_and_si512(x,mask),zero));}
 size_t k=WORDS-u,off=(16+2*(WORDS/8)+(u+7)/8+7)&~7UL;return (off+(k/4)*31+(k%4)*8+7)&~7UL;
}
static uint64_t disk_cost(const uint64_t*p,size_t d){return ROUND4K(HEADER+d*IDX+p[d])+POOL_DISK;}
static uint64_t ram_cost(const uint64_t*p,size_t d,size_t n){return ROUND4K(p[n]-p[d]+64)+ROUND4K(n*IDX)+POOL_RAM+WORK;}
static uint64_t sat_sub(uint64_t a,uint64_t b){return a>b?a-b:0;}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
int main(int argc,char**argv){if(argc!=3){fprintf(stderr,"usage: plan logical_bits directory\n");return 2;}char*end;uint64_t goal=strtoull(argv[1],&end,10);if(*end||!goal||goal>1000000000000ULL)return 2;size_t n=(goal+BLOCK_BITS-1)/BLOCK_BITS;uint64_t*prefix=calloc(n+1,sizeof *prefix);if(!prefix)return 2;double t=now();
#pragma omp parallel for num_threads(4) schedule(static)
 for(size_t i=1;i<=n;i++)prefix[i]=extent(i-1);
 for(size_t i=1;i<=n;i++)prefix[i]+=prefix[i-1];
 struct statvfs s;if(statvfs(argv[2],&s))return 2;uint64_t df=(uint64_t)s.f_bavail*s.f_frsize,lim=readnum("memory.max"),cur=readnum("memory.current");if(!lim||!cur||lim<=cur){fprintf(stderr,"No finite cgroup budget available\n");return 2;}uint64_t rf=lim-cur;
 printf("target_bits=%"PRIu64" blocks=%zu payload=%"PRIu64" prefix_bytes=%zu seconds=%.3f\n",(uint64_t)(n*BLOCK_BITS),n,prefix[n],(n+1)*sizeof *prefix,now()-t);
 printf("disk_available=%"PRIu64" cgroup_limit=%"PRIu64" cgroup_current=%"PRIu64" ram_available=%"PRIu64"\n",df,lim,cur,rf);
 printf("disk_pool_budget=%"PRIu64" ram_pool_budget=%"PRIu64" workspace=%"PRIu64"\n",(uint64_t)POOL_DISK,(uint64_t)POOL_RAM,(uint64_t)WORK);
 const unsigned reserves[]={0,8,16,32,64};for(size_t i=0;i<sizeof reserves/sizeof *reserves;i++){uint64_t res=reserves[i]*MIB,db=sat_sub(df,res),rb=sat_sub(rf,res);size_t l=0,h=n;while(l<h){size_t m=l+(h-l+1)/2;if(disk_cost(prefix,m)<=db)l=m;else h=m-1;}size_t d=l; l=d;h=n;while(l<h){size_t m=l+(h-l+1)/2;if(ram_cost(prefix,d,m)<=rb)l=m;else h=m-1;}size_t best=l;uint64_t need=ram_cost(prefix,d,n);int feasible=disk_cost(prefix,d)<=db&&need<=rb;printf("reserve_each_MiB=%u disk_blocks=%zu target_ram_blocks=%zu target_disk_bytes=%"PRIu64" target_ram_bytes=%"PRIu64" extra_ram_bytes=%"PRIu64" max_blocks=%zu max_bits=%"PRIu64" status=%s\n",reserves[i],d,n-d,disk_cost(prefix,d),need,sat_sub(need,rb),best,(uint64_t)(best*BLOCK_BITS),feasible?"FIT_MODEL_ONLY":"NO_GO");}
 struct rusage r;getrusage(RUSAGE_SELF,&r);printf("planner_peak_RSS_KiB=%ld\n",r.ru_maxrss);free(prefix);return 0;}
