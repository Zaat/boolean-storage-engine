#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <pthread.h>
#include <time.h>
#include <inttypes.h>
#include <errno.h>
#include <string.h>
#include <stdatomic.h>
#include <immintrin.h>
#define BLK (1UL<<20)
#define SLOT (796UL<<10)
#define WORDS (BLK/8)
#define TAG (WORDS/8)
#ifndef BATCH
#define BATCH 4
#endif
static uint64_t total,ram,disk,nb,fsz,*heap;
static int fd,nt,phase;
static atomic_uint_fast64_t done,errors,used,ck;
static atomic_int finished;
static uint64_t peak;
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static uint64_t mix(uint64_t x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
// One quarter of words uniform, rest pseudorandom; positions are not a stored implicit pattern.
static uint64_t orig(uint64_t i){uint64_t x=mix(i);return ((x&3)==0)?((x&4)?UINT64_MAX:0):x;}
static void die(const char*s){perror(s);exit(1);}
static uint64_t cg(void){FILE*f=fopen("/sys/fs/cgroup/memory.current","r");unsigned long long x=0;if(f){fscanf(f,"%llu",&x);fclose(f);}return x;}
static void io(void *p,size_t n,uint64_t off,int wr){size_t d=0;while(d<n){ssize_t r=wr?pwrite(fd,(char*)p+d,n-d,off+d):pread(fd,(char*)p+d,n-d,off+d);if(r<0&&errno==EINTR)continue;if(r<=0){if(!r)errno=EIO;die(wr?"pwrite":"pread");}d+=r;}}
// 2-bit per-word tags: 0=zero, 1=all ones, 2=literal. All 64-bit values supported.
// Fixed slots leave slack; incompressible blocks that exceed the slot fail explicitly.
// One literal bitmap bit per word, plus one sign bit per uniform word.
// Signs follow the variable-length literal array; all payloads explicitly encoded.
static size_t encode(const uint64_t *p,size_t n,uint8_t *out){
    memset(out,0,SLOT); uint8_t signs[TAG+2]={0};uint64_t*lit=(uint64_t*)(out+TAG);size_t k=0,j=0,sp=0;
    const __m512i zero=_mm512_setzero_si512(),ones=_mm512_set1_epi64(-1);
    for(;j+8<=n;j+=8){__m512i v=_mm512_loadu_si512(p+j);unsigned z=_mm512_cmpeq_epi64_mask(v,zero),o=_mm512_cmpeq_epi64_mask(v,ones),u=z|o,l=(~u)&255,c=__builtin_popcount(l);if(TAG+8*(k+c)>SLOT){errno=ENOSPC;die("literal overflow");}out[j/8]=l;_mm512_mask_compressstoreu_epi64(lit+k,l,v);k+=c;unsigned bits=_pext_u32(o,u)<<(sp%8);signs[sp/8]|=bits;signs[sp/8+1]|=bits>>8;sp+=8-c;}
    for(;j<n;j++){uint64_t v=p[j];if(v==0||v==UINT64_MAX){signs[sp/8]|=(v!=0)<<(sp%8);sp++;}else{if(TAG+8*(k+1)>SLOT){errno=ENOSPC;die("literal overflow");}out[j/8]|=1u<<(j%8);lit[k++]=v;}}
    size_t sb=(sp+7)/8;if(TAG+8*k+sb>SLOT){errno=ENOSPC;die("sign overflow");}memcpy(out+TAG+8*k,signs,sb);return TAG+8*k+sb;
}
static size_t literal_count(const uint8_t*in){size_t k=0;for(size_t j=0;j<TAG/8;j++){uint64_t x;memcpy(&x,in+8*j,8);k+=__builtin_popcountll(x);}return k;}
static void decode(uint64_t*p,size_t n,const uint8_t*in){size_t count=literal_count(in),k=0,j=0,sp=0;if(count>n||TAG+8*count+(n-count+7)/8>SLOT){errno=EIO;die("invalid compressed length");}const uint64_t*lit=(const uint64_t*)(in+TAG);const uint8_t*signs=in+TAG+8*count;const __m512i ones=_mm512_set1_epi64(-1);for(;j+8<=n;j+=8){unsigned l=in[j/8],u=(~l)&255,c=__builtin_popcount(l),b=8-c,o=0;if(b){unsigned bits=signs[sp/8]>>(sp%8);if(sp%8+b>8)bits|=(unsigned)signs[sp/8+1]<<(8-sp%8);o=_pdep_u32(bits,u);sp+=b;}__m512i v=_mm512_maskz_expandloadu_epi64(l,lit+k);v=_mm512_mask_mov_epi64(v,o,ones);_mm512_storeu_si512(p+j,v);k+=c;}for(;j<n;j++){if(in[j/8]&(1u<<(j%8)))p[j]=lit[k++];else{p[j]=(signs[sp/8]&(1u<<(sp%8)))?UINT64_MAX:0;sp++;}}if(k!=count){errno=EIO;die("bad count");}}
static void process(uint64_t*p,size_t n,uint64_t base){uint64_t er=0,c=0;if(phase==0){for(size_t j=0;j<n;j++)p[j]=orig(base+j);}else if(phase==1){for(size_t j=0;j<n;j++)p[j]=~p[j];}else{for(size_t j=0;j<n;j++){uint64_t v=p[j];er+=__builtin_popcountll(v^~orig(base+j));c^=v;}atomic_fetch_add(&errors,er);atomic_fetch_xor(&ck,c);}}
// Complement stored tags and literal values in place. No lazy flags or implicit inversion.
static size_t invert_encoded(uint8_t *in,size_t n){size_t k=literal_count(in);if(k>n||TAG+8*k+(n-k+7)/8>SLOT){errno=EIO;die("invalid compressed length");}uint64_t*lit=(uint64_t*)(in+TAG);for(size_t j=0;j<k;j++)lit[j]=~lit[j];size_t sb=(n-k+7)/8;uint8_t*signs=in+TAG+8*k;for(size_t j=0;j<sb;j++)signs[j]=~signs[j];return TAG+8*k+sb;}
static void*worker(void*arg){uint64_t id=(uintptr_t)arg,lo=nb*id/nt,hi=nb*(id+1)/nt;uint8_t *buf;uint64_t *raw;if(posix_memalign((void**)&buf,4096,BATCH*SLOT)||posix_memalign((void**)&raw,4096,BLK))die("memalign");for(uint64_t b=lo;b<hi;){size_t count=hi-b<BATCH?hi-b:BATCH,len=count*SLOT;if(phase)io(buf,len,b*SLOT,0);for(size_t k=0;k<count;k++){uint64_t pos=(b+k)*BLK;size_t n=(disk-pos<BLK?disk-pos:BLK)/8;if(phase==1){atomic_fetch_add(&used,invert_encoded(buf+k*SLOT,n));}else{if(phase)decode(raw,n,buf+k*SLOT);process(raw,n,pos/8);if(phase==0)atomic_fetch_add(&used,encode(raw,n,buf+k*SLOT));}atomic_fetch_add(&done,n*8);}if(phase!=2)io(buf,len,b*SLOT,1);b+=count;}free(raw);free(buf);uint64_t rp=ram/4096;lo=rp*id/nt*4096;hi=rp*(id+1)/nt*4096;process(heap+lo/8,(hi-lo)/8,(disk+lo)/8);atomic_fetch_add(&done,hi-lo);return NULL;}
static void*monitor(void*arg){double st=now(),last=st;while(!atomic_load(&finished)){uint64_t c=cg();if(c>peak)peak=c;double t=now();if(t-last>=4){printf("phase=%d progress_bytes=%"PRIuFAST64" elapsed=%.3f cgroup=%"PRIu64"\n",phase,atomic_load(&done),t-st,c);last=t;}usleep(100000);}return NULL;}
int main(int argc,char**argv){if(argc!=4){fprintf(stderr,"usage: %s logical_bytes ram_MiB workers\n",argv[0]);return 1;}setvbuf(stdout,NULL,_IOLBF,0);total=strtoull(argv[1],0,10);ram=strtoull(argv[2],0,10)<<20;nt=atoi(argv[3]);if(total<=ram||total%8||nt<1||nt>32)return 1;disk=total-ram;nb=(disk+BLK-1)/BLK;fsz=nb*SLOT;char path[]="/mnt/data/heap_v3_backing_XXXXXX";fd=mkstemp(path);if(fd<0)die("mkstemp");if(unlink(path))die("unlink");if(fcntl(fd,F_SETFL,fcntl(fd,F_GETFL)|O_DIRECT))die("O_DIRECT");double t=now();int e=posix_fallocate(fd,0,fsz);if(e){errno=e;die("fallocate");}heap=mmap(0,ram,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(heap==MAP_FAILED)die("mmap");madvise(heap,ram,MADV_HUGEPAGE);printf("bits=%"PRIu64" logical_bytes=%"PRIu64" ram_bytes=%"PRIu64" disk_logical_bytes=%"PRIu64" disk_reserved_bytes=%"PRIu64" blocks=%"PRIu64" workers=%d reserve_s=%.6f cgroup_initial=%"PRIu64"\n",total*8,total,ram,disk,fsz,nb,nt,now()-t,cg());peak=cg();pthread_t a[32],m;for(phase=0;phase<3;phase++){atomic_store(&done,0);atomic_store(&used,0);atomic_store(&finished,0);t=now();pthread_create(&m,0,monitor,0);for(int i=0;i<nt;i++)if(pthread_create(&a[i],0,worker,(void*)(uintptr_t)i))die("pthread_create");for(int i=0;i<nt;i++)pthread_join(a[i],0);double ops=now()-t;if(phase!=2&&fdatasync(fd))die("fdatasync");double dur=now()-t;atomic_store(&finished,1);pthread_join(m,0);printf("phase=%d complete ops_s=%.6f sync_s=%.6f total_s=%.6f logical_processed=%"PRIuFAST64" encoded_bytes=%"PRIuFAST64" cgroup=%"PRIu64"\n",phase,ops,dur-ops,dur,atomic_load(&done),atomic_load(&used),cg());}struct stat st;if(fstat(fd,&st))die("fstat");struct rusage u;getrusage(RUSAGE_SELF,&u);printf("errors=%"PRIuFAST64" checksum=%016"PRIxFAST64" file_allocated_bytes=%lld peak_RSS_KiB=%ld sampled_cgroup_peak=%"PRIu64"\n",atomic_load(&errors),atomic_load(&ck),(long long)st.st_blocks*512,u.ru_maxrss,peak);close(fd);munmap(heap,ram);return atomic_load(&errors)?2:0;}
