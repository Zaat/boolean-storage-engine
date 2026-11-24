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
static uint64_t disk,ram,chunk; static int fd,nt,phase,direct; static uint64_t *heap; static atomic_uint_fast64_t done,errors,check; static atomic_int finished;
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static uint64_t mix(uint64_t x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
static void die(const char*s){perror(s);exit(1);}
static uint64_t cg(void){FILE*f=fopen("/sys/fs/cgroup/memory.current","r");unsigned long long x=0;if(f){fscanf(f,"%llu",&x);fclose(f);}return x;}
static void io(void *p,size_t n,uint64_t off,int wr){size_t d=0;while(d<n){ssize_t r=wr?pwrite(fd,(char*)p+d,n-d,off+d):pread(fd,(char*)p+d,n-d,off+d);if(r<0&&errno==EINTR)continue;if(r<=0){if(!r)errno=EIO;die(wr?"pwrite":"pread");}d+=r;}}
static void process(uint64_t*p,uint64_t n,uint64_t start){uint64_t err=0,ck=0; if(phase==0){for(uint64_t j=0;j<n;j++)p[j]=mix(start+j);}else if(phase==1){for(uint64_t j=0;j<n;j++)p[j]=~p[j];}else{for(uint64_t j=0;j<n;j++){uint64_t v=p[j];err+=__builtin_popcountll(v^~mix(start+j));ck^=v;}atomic_fetch_add(&errors,err);atomic_fetch_xor(&check,ck);}}
static void*worker(void *arg){uint64_t id=(uintptr_t)arg, *buf=NULL; if(posix_memalign((void**)&buf,4096,chunk))die("memalign");uint64_t dp=disk/4096,lo=(dp*id/nt)*4096,hi=(dp*(id+1)/nt)*4096;for(uint64_t off=lo;off<hi;off+=chunk){uint64_t len=hi-off<chunk?hi-off:chunk;if(phase)io(buf,len,off,0);process(buf,len/8,off/8);if(phase!=2)io(buf,len,off,1);atomic_fetch_add(&done,len);}free(buf);uint64_t rp=ram/4096;lo=(rp*id/nt)*4096;hi=(rp*(id+1)/nt)*4096;if(hi>lo){process(heap+lo/8,(hi-lo)/8,(disk+lo)/8);atomic_fetch_add(&done,hi-lo);}return NULL;}
static uint64_t peak;static void*monitor(void*arg){double start=now(),last=start;while(!atomic_load(&finished)){uint64_t c=cg();if(c>peak)peak=c;double t=now();if(t-last>=5){printf("phase=%d progress_bytes=%"PRIuFAST64" elapsed=%.3f cgroup=%"PRIu64"\n",phase,atomic_load(&done),t-start,c);last=t;}usleep(100000);}return NULL;}
int main(int argc,char**argv){if(argc!=6){fprintf(stderr,"usage: %s disk_bytes ram_MiB threads chunk_MiB direct\n",argv[0]);return 1;}setvbuf(stdout,NULL,_IOLBF,0);disk=strtoull(argv[1],0,10)&~4095ULL;ram=strtoull(argv[2],0,10)<<20;nt=atoi(argv[3]);chunk=strtoull(argv[4],0,10)<<20;direct=atoi(argv[5]);if(nt<1||nt>32||!chunk||!disk)return 1;char path[]="/mnt/data/hybrid_heap_XXXXXX";fd=mkstemp(path);if(fd<0)die("mkstemp");if(unlink(path))die("unlink");if(direct&&fcntl(fd,F_SETFL,fcntl(fd,F_GETFL)|O_DIRECT))die("O_DIRECT");double t=now();int e=posix_fallocate(fd,0,disk);if(e){errno=e;die("fallocate");}if(ram){heap=mmap(0,ram,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(heap==MAP_FAILED)die("mmap");madvise(heap,ram,MADV_HUGEPAGE);}printf("disk=%"PRIu64" ram=%"PRIu64" bits=%"PRIu64" threads=%d chunk=%"PRIu64" direct=%d reserve_s=%.6f cgroup_initial=%"PRIu64"\n",disk,ram,(disk+ram)*8,nt,chunk,direct,now()-t,cg());peak=cg();pthread_t a[32],m;for(phase=0;phase<3;phase++){atomic_store(&done,0);atomic_store(&finished,0);t=now();pthread_create(&m,0,monitor,0);for(int i=0;i<nt;i++)if(pthread_create(&a[i],0,worker,(void*)(uintptr_t)i))die("pthread_create");for(int i=0;i<nt;i++)pthread_join(a[i],0);double ops=now()-t;if(phase!=2&&fdatasync(fd))die("fdatasync");double dur=now()-t;atomic_store(&finished,1);pthread_join(m,0);printf("phase=%d complete ops_s=%.6f sync_s=%.6f total_s=%.6f cgroup=%"PRIu64"\n",phase,ops,dur-ops,dur,cg());if(!direct){e=posix_fadvise(fd,0,disk,POSIX_FADV_DONTNEED);if(e){errno=e;die("fadvise");}}}struct stat st;if(fstat(fd,&st))die("fstat");struct rusage u;getrusage(RUSAGE_SELF,&u);printf("errors=%"PRIuFAST64" checksum=%016"PRIxFAST64" file_allocated_bytes=%lld peak_RSS_KiB=%ld sampled_cgroup_peak=%"PRIu64"\n",atomic_load(&errors),atomic_load(&check),(long long)st.st_blocks*512,u.ru_maxrss,peak);close(fd);if(ram)munmap(heap,ram);return atomic_load(&errors)?2:0;}
