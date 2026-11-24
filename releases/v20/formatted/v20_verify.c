#define V20_NO_MAIN
#include "v20_large.c"
#undef main
int main(int argc,char**argv){
    if(argc!=3)return 2;
    uint64_t bytes=strtoull(argv[1],0,10)<<20;
    const char*path=argv[2];
    size_t m=4000;
    uint64_t ix[m];
    for(size_t i=0;i<m;i++)ix[i]=mix(i+12354789)%(bytes*8);
    ix[0]=0;
    ix[1]=bytes*8-1;
    ix[2]=ix[3];
    qsort(ix,m,8,cmp64);
    S*s=v19_open(path,bytes,0,65536);
    uint8_t *window=malloc(CHUNK+64),tmp[PS+128];
    uint64_t p[W];
    uint64_t start=UINT64_MAX,k=0,err=0,readn=0;
    size_t valid=0;
    double t=now();
    for(uint64_t i=0;i<s->count;i++){
        E e=s->e[i];
        uint64_t want=e.off&~(CHUNK-1);
        if(e.off>=start&&e.off-start<=valid&&e.n<=valid-(e.off-start)){
            decode(window+(e.off-start),p);
        }else if((start==UINT64_MAX||want==start+CHUNK)&&e.off-want+e.n<=CHUNK){
            start=want;
            valid=s->end-start<CHUNK?s->end-start:CHUNK;
            nread(s,window,valid,start);
            readn+=valid;
            memset(window+valid,0,64);
            decode(window+e.off-start,p);
        }else if(start!=UINT64_MAX&&e.off>=start+CHUNK&&e.off<start+CHUNK+PS&&e.off-want+e.n<=CHUNK){
            start=want;
            valid=s->end-start<CHUNK?s->end-start:CHUNK;
            nread(s,window,valid,start);
            readn+=valid;
            memset(window+valid,0,64);
            decode(window+e.off-start,p);
        }else{
            nread(s,tmp,e.n,e.off);
            memset(tmp+e.n,0,64);
            readn+=e.n;
            decode(tmp,p);
        }
        for(size_t j=0;j<W;j++){
            uint64_t word=i*W+j,w=orig(word);
            while(k<m&&ix[k]/64==word){
                w^=1ULL<<(ix[k]%64);
                k++;
            }
            err+=p[j]!=w;
        }
    }
    double dt=now()-t;
    struct rusage r;
    getrusage(RUSAGE_SELF,&r);
    printf("verify bits=%lu seconds=%.6f errors=%lu flips_consumed=%lu peak_RSS_KiB=%ld submitted_read_bytes=%lu\n",bytes*8,dt,err,k,r.ru_maxrss,readn);
    v19_close(s);
    free(window);
    if(!err&&k==m)unlink(path);
    return err||k!=m?3:0;
}
