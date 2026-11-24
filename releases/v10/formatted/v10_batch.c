/* V10 matched cache and page-grouped XOR experiment. Build with gcc -O3 -march=native -pthread -DBLOCK_SHIFT=14 */
#define main v9_main
#include "hybrid_v9.c"
#undef main
#define OPS 40000
#define BSIZE 4096
struct Op {
    int k;
    unsigned j;
    uint64_t b;
};
static int cmp(const void*a,const void*b){
    const struct Op*x=a,*y=b;
    return (x->k>y->k)-(x->k<y->k);
}
int main(int argc,char **argv){
    if(argc!=2)return 1;
    setenv("V9_PACKED","1",1);
    uint64_t *ref=malloc(RN*BLK),*tmp=malloc(BLK);
    struct Op *ops=malloc(OPS*sizeof(*ops)),*batch=malloc(BSIZE*sizeof(*batch));
    if(!ref||!tmp||!ops||!batch)die("malloc");
    if(posix_memalign((void**)&rbuf,4096,BLK+4096)||posix_memalign((void**)&rlit,64,BLK)||posix_memalign((void**)&rsign,64,MASK+64))die("scratch");
    for(int i=0;i<OPS;i++){
        uint64_t x=mix(i+124),y=mix(x),region=((i/500)%2==0&&x%10<9)?(y%4):(y%64),word=region*(1UL<<17)+mix(y)%(1UL<<17);
        ops[i]=(struct Op){
            word/W,word%W,1ULL<<(mix(y+1)%64)
        };
    }
    for(int rep=0;rep<3;rep++)for(int step=0;step<3;step++){
        int mode=(step+rep)%3;
        rfd=open(argv[1],O_CREAT|O_EXCL|O_RDWR,0600);
        if(rfd<0)die("open");
        if(unlink(argv[1]))die("unlink");
        memset(ex,0,sizeof(ex));
        nh=tail=wrbytes=relocs=0;
        for(int k=0;k<RN;k++){
            for(size_t j=0;j<W;j++)ref[k*W+j]=orig(k*W+j);
            rput(k,ref+k*W);
        }
        if(fdatasync(rfd))die("sync");
        wrbytes=relocs=0;
        CachePage c[RC];
        int map[RN],prev[RC],next[RC],head=0,end=RC-1;
        for(int k=0;k<RN;k++)map[k]=-1;
        for(int a=0;a<RC;a++){
            c[a]=(CachePage){
                -1,0,malloc(BLK)
            };
            if(!c[a].p)die("alloc");
            prev[a]=a-1;
            next[a]=a==RC-1?-1:a+1;
        }
        uint64_t hits=0,loads=0;
        double t=now();
        if(mode<2){
            for(int i=0;i<OPS;i++){
                struct Op o=ops[i];
                int a=-1,v=0;
                if(mode==0){
                    for(int j=0;j<RC;j++){
                        if(c[j].key==o.k)a=j;
                        if(c[j].tick<c[v].tick)v=j;
                    }
                }else{
                    a=map[o.k];
                    v=head;
                }
                if(a>=0)hits++;
                else{
                    a=v;
                    if(c[a].key>=0){
                        rput(c[a].key,c[a].p);
                        map[c[a].key]=-1;
                    }
                    rget(o.k,c[a].p);
                    loads++;
                    c[a].key=o.k;
                    map[o.k]=a;
                }
                if(mode==1&&a!=end){
                    if(prev[a]>=0)next[prev[a]]=next[a];
                    else head=next[a];
                    prev[next[a]]=prev[a];
                    prev[a]=end;
                    next[a]=-1;
                    next[end]=a;
                    end=a;
                }
                c[a].tick=i+1;
                c[a].p[o.j]^=o.b;
            }
            for(int a=0;a<RC;a++)if(c[a].key>=0)rput(c[a].key,c[a].p);
        }
        else{
            for(int i=0;i<OPS;i+=BSIZE){
                int n=OPS-i<BSIZE?OPS-i:BSIZE;
                memcpy(batch,ops+i,n*sizeof(*batch));
                qsort(batch,n,sizeof(*batch),cmp);
                for(int j=0;j<n;){
                    int k=batch[j].k;
                    rget(k,tmp);
                    loads++;
                    do{
                        tmp[batch[j].j]^=batch[j].b;
                        j++;
                    }
                    while(j<n&&batch[j].k==k);
                    rput(k,tmp);
                }
            }
        }
        if(fdatasync(rfd))die("sync");
        double dt=now()-t;
        for(int i=0;i<OPS;i++)ref[(size_t)ops[i].k*W+ops[i].j]^=ops[i].b;
        unsigned errs=0;
        for(int k=0;k<RN;k++){
            rget(k,tmp);
            errs+=memcmp(tmp,ref+k*W,BLK)!=0;
        }
        rcheck();
        printf("rep=%d mode=%d seconds=%.6f updates_per_s=%.1f loads=%lu hits=%lu written=%lu errors=%u\n",rep,mode,dt,OPS/dt,loads,hits,wrbytes,errs);
        fflush(stdout);
        for(int a=0;a<RC;a++)free(c[a].p);
        close(rfd);
        if(errs)return 3;
    }
    return 0;
}
