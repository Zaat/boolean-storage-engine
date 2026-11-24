// Independent full readback after V21 benchmark updates. Never deletes the input.
#define V20_NO_MAIN
#include "v20_large.c"
#include <omp.h>
int main(int argc,char**argv){
    if(argc!=4)return 2;
    uint64_t bytes=strtoull(argv[1],0,10)<<20;
    int workers=atoi(argv[3]);
    if(workers<1||workers>64)return 2;
    size_t m=4000;
    uint64_t ix[m];
    for(size_t i=0;i<m;i++)ix[i]=mix(i+12354789)%(bytes*8);
    ix[0]=0;
    ix[1]=bytes*8-1;
    ix[2]=ix[3];
    qsort(ix,m,8,cmp64);
    S*s=v19_open(argv[2],bytes,0,65536);
    uint64_t err=0,consumed=0,traffic=0;
    double t=now();
#pragma omp parallel num_threads(workers) reduction(+:err,consumed,traffic)
    {
        int id=omp_get_thread_num(),nt=omp_get_num_threads();
        uint64_t a=s->count*id/nt,b=s->count*(id+1)/nt,start=UINT64_MAX;
        size_t k=0,valid=0;
        while(k<m&&ix[k]/(PS*8)<a)k++;
        uint8_t *window=malloc(CHUNK+PS+128),tmp[PS+128];
        uint64_t p[W];
        if(!window)die("verify window");
        for(uint64_t i=a;i<b;i++){
            E e=s->e[i];
            uint64_t want=e.off&~(CHUNK-1);
            if(start!=UINT64_MAX&&e.off>=start&&e.off-start<=valid&&e.n<=valid-(e.off-start)){
                decode(window+e.off-start,p);
            }else if(start==UINT64_MAX||want>=start&&want-start<=CHUNK*2){
                start=want;
                valid=s->end-start<CHUNK+PS?s->end-start:CHUNK+PS;
                nread(s,window,valid,start);
                traffic+=valid;
                memset(window+valid,0,64);
                decode(window+e.off-start,p);
            }else{
                nread(s,tmp,e.n,e.off);
                memset(tmp+e.n,0,64);
                traffic+=e.n;
                decode(tmp,p);
            }
            for(size_t j=0;j<W;j++){
                uint64_t word=i*W+j,w=orig(word);
                while(k<m&&ix[k]/64==word){
                    w^=1ULL<<(ix[k]%64);
                    k++;
                    consumed++;
                }
                err+=p[j]!=w;
            }
        }
        free(window);
    }
    double dt=now()-t;
    struct rusage r;
    getrusage(RUSAGE_SELF,&r);
    printf("verify workers=%d bits=%lu seconds=%.6f Gbit_per_s=%.3f errors=%lu flips_consumed=%lu peak_RSS_KiB=%ld submitted_read_bytes=%lu\n",workers,bytes*8,dt,bytes*8/dt/1e9,err,consumed,r.ru_maxrss,traffic);
    v19_close(s);
    return err||consumed!=m?3:0;
}
