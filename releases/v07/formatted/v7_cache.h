/* Variable-size extent allocator and decoded write-back cache for the V7 codec.
 * Single-threaded random-update mode; bulk mode retains packed groups.
 * This is an ephemeral benchmark, not a crash-recoverable database. */
typedef struct {
    uint64_t off;
    size_t len,cap;
}
Ext;
typedef struct {
    int key;
    uint64_t tick;
    uint64_t *p;
}
CachePage;
#define RN 64
#define RC 8
#define RO 2000
static Ext ex[RN], holes[RN*4+4];
static size_t nh;
static uint64_t tail,wrbytes,relocs;
static uint8_t *rbuf,*rsign;
static uint64_t *rlit;
static int rfd;
static void release_extent(uint64_t off,size_t cap){
    if(!cap)return;
    size_t i=0;
    while(i<nh&&holes[i].off<off)i++;
    if(nh>=sizeof(holes)/sizeof(*holes))exit(8);
    memmove(holes+i+1,holes+i,(nh-i)*sizeof(*holes));
    holes[i]=(Ext){
        off,0,cap
    };
    nh++;
    if(i&&holes[i-1].off+holes[i-1].cap==holes[i].off){
        holes[i-1].cap+=holes[i].cap;
        memmove(holes+i,holes+i+1,(--nh-i)*sizeof(*holes));
        i--;
    }
    if(i+1<nh&&holes[i].off+holes[i].cap==holes[i+1].off){
        holes[i].cap+=holes[i+1].cap;
        memmove(holes+i+1,holes+i+2,(--nh-i-1)*sizeof(*holes));
    }
    if(nh&&holes[nh-1].off+holes[nh-1].cap==tail){
        tail=holes[--nh].off;
        if(ftruncate(rfd,tail))die("truncate");
    }
}
static uint64_t alloc_extent(size_t cap){
    size_t i=nh;
    for(size_t j=0;j<nh;j++)if(holes[j].cap>=cap&&(i==nh||holes[j].cap<holes[i].cap))i=j;
    if(i==nh){
        uint64_t o=tail;
        tail+=cap;
        return o;
    }
    uint64_t o=holes[i].off;
    holes[i].off+=cap;
    holes[i].cap-=cap;
    if(!holes[i].cap){
        memmove(holes+i,holes+i+1,(--nh-i)*sizeof(*holes));
    }
    return o;
}
static void rio(void*p,size_t n,uint64_t off,int write){
    size_t d=0;
    while(d<n){
        ssize_t x=write?pwrite(rfd,(char*)p+d,n-d,off+d):pread(rfd,(char*)p+d,n-d,off+d);
        if(x<0&&errno==EINTR)continue;
        if(x<=0)die("random io");
        d+=x;
    }
    if(write)wrbytes+=n;
}
static void rput(int k,const uint64_t *p){
    size_t n=encode(p,rbuf,rlit,rsign),cap=(n+4095)&~4095UL;
    Ext old=ex[k];
    uint64_t off;
    if(old.cap>=cap){
        off=old.off;
        memset(rbuf+n,0,cap-n);
        rio(rbuf,cap,off,1);
        ex[k]=(Ext){
            off,n,cap
        };
        release_extent(off+cap,old.cap-cap);
    }
    else{
        off=alloc_extent(cap);
        memset(rbuf+n,0,cap-n);
        rio(rbuf,cap,off,1);
        ex[k]=(Ext){
            off,n,cap
        };
        if(old.cap){
            relocs++;
            release_extent(old.off,old.cap);
        }
    }
}
static void rget(int k,uint64_t *p){
    Ext e=ex[k];
    rio(rbuf,e.cap,e.off,0);
    decode(rbuf,p);
}
static uint64_t rlive(void){
    uint64_t z=0;
    for(int i=0;i<RN;i++)z+=ex[i].cap;
    return z;
}
static void rcheck(void){
    for(int i=0;i<RN;i++)for(int j=i+1;j<RN;j++)if(ex[i].off<ex[j].off+ex[j].cap&&ex[j].off<ex[i].off+ex[i].cap)exit(9);
    uint64_t freeb=0;
    for(size_t i=0;i<nh;i++)freeb+=holes[i].cap;
    if(rlive()+freeb!=tail)exit(10);
}
/* In-place leftward compaction: each complete extent is buffered before moving.
 * Source order guarantees that a write cannot clobber an unread later extent. */
static void rcompact(void){
    int order[RN];
    for(int i=0;i<RN;i++){
        int j=i;
        while(j>0&&ex[order[j-1]].off>ex[i].off){
            order[j]=order[j-1];
            j--;
        }
        order[j]=i;
    }
    uint64_t dest=0;
    for(int i=0;i<RN;i++){
        Ext *e=ex+order[i];
        if(dest!=e->off){
            rio(rbuf,e->cap,e->off,0);
            rio(rbuf,e->cap,dest,1);
            e->off=dest;
        }
        dest+=e->cap;
    }
    if(ftruncate(rfd,dest)||fdatasync(rfd))die("compact");
    tail=dest;
    nh=0;
    rcheck();
}
static int random_mode(const char *path){
    uint64_t *ref=malloc(RN*BLK),*tmp=malloc(BLK);
    if(!ref||!tmp)die("ref");
    if(posix_memalign((void**)&rbuf,4096,BLK+4096)||posix_memalign((void**)&rlit,64,BLK)||posix_memalign((void**)&rsign,64,MASK+64))die("scratch");
    for(int policy=0;policy<3;policy++){
        rfd=open(path,O_CREAT|O_EXCL|O_RDWR|O_DIRECT,0600);
        if(rfd<0)die("cache open");
        if(unlink(path))die("unlink");
        memset(ex,0,sizeof(ex));
        nh=tail=wrbytes=relocs=0;
        for(int k=0;k<RN;k++){
            for(size_t j=0;j<W;j++)ref[k*W+j]=orig(k*W+j);
            rput(k,ref+k*W);
        }
        if(fdatasync(rfd))die("sync");
        wrbytes=relocs=0;
        CachePage c[RC];
        uint64_t ghost[RN]={
            0
        },hits=0,bypass=0,evict=0;
        for(int i=0;i<RC;i++){
            c[i]=(CachePage){
                -1,0,malloc(BLK)
            };
            if(!c[i].p)die("cache");
        }
        double t=now();
        for(uint64_t i=1;i<=RO;i++){
            uint64_t x=mix(i+123),y=mix(x);
            int k=((i/500)%2==0&&x%10<9)?(y%4):(y%RN);
            size_t j=mix(y)%W;
            uint64_t b=1ULL<<(mix(y+1)%64);
            ref[k*W+j]^=b;
            int hit=-1,victim=0;
            for(int a=0;a<RC;a++){
                if(c[a].key==k)hit=a;
                if(c[a].tick<c[victim].tick)victim=a;
            }
            if(hit>=0){
                hits++;
                c[hit].tick=i;
                c[hit].p[j]^=b;
                ghost[k]=i;
                continue;
            }
            int admit=policy==1||(policy==2&&ghost[k]&&i-ghost[k]<=RC*4);
            ghost[k]=i;
            if(admit){
                if(c[victim].key>=0){
                    rput(c[victim].key,c[victim].p);
                    evict++;
                }
                rget(k,c[victim].p);
                c[victim].key=k;
                c[victim].tick=i;
                c[victim].p[j]^=b;
            }
            else{
                rget(k,tmp);
                tmp[j]^=b;
                rput(k,tmp);
                bypass++;
            }
        }
        for(int a=0;a<RC;a++){
            if(c[a].key>=0)rput(c[a].key,c[a].p);
            free(c[a].p);
        }
        if(fdatasync(rfd))die("sync");
        double dt=now()-t;
        unsigned errs=0;
        for(int k=0;k<RN;k++){
            rget(k,tmp);
            errs+=memcmp(tmp,ref+k*W,BLK)!=0;
        }
        rcheck();
        printf("policy=%d seconds=%.6f updates_per_s=%.3f hits=%lu bypass=%lu evictions=%lu written=%lu relocations=%lu file_bytes=%lu live_bytes=%lu errors=%u\n",policy,dt,RO/dt,hits,bypass,evict,wrbytes,relocs,tail,rlive(),errs);
        fflush(stdout);
        if(errs)return 3;
        if(policy==2){
            for(int stage=0;stage<4;stage++){
                for(int k=0;k<RN;k++){
                    for(size_t j=0;j<W;j++)ref[k*W+j]=stage==0||stage==3?0:stage==1?mix(k*W+j):j<W/2?mix(k*W+j):0;
                    rput(k,ref+k*W);
                }
                if(fdatasync(rfd))die("sync");
                errs=0;
                for(int k=0;k<RN;k++){
                    rget(k,tmp);
                    errs+=memcmp(tmp,ref+k*W,BLK)!=0;
                }
                rcheck();
                printf("distribution=%d file_bytes=%lu live_bytes=%lu errors=%u\n",stage,tail,rlive(),errs);
                fflush(stdout);
                if(errs)return 3;
            }
            uint64_t before=tail;
            rcompact();
            errs=0;
            for(int k=0;k<RN;k++){
                rget(k,tmp);
                errs+=memcmp(tmp,ref+k*W,BLK)!=0;
            }
            printf("compaction_before=%lu after=%lu errors=%u\n",before,tail,errs);
            if(errs)return 3;
        }
        close(rfd);
    }
    free(ref);
    free(tmp);
    free(rbuf);
    free(rlit);
    free(rsign);
    return 0;
}
