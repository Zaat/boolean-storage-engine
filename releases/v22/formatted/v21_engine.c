// V21: parallel streaming compression, sector coalescing and bounded Linux AIO reads.
// Reuses V20 format and V19 single-owner writes. Benchmark-only; quiescent read phases.
#define V20_NO_MAIN
#include "v20_large.c"
#include <omp.h>
#define BATCH21 512
#define STRIDE21 (PS+128)
#define RANGE21 (64UL<<10)
static void stream21(const char*path,uint64_t bytes,int workers){
    int f=open(path,O_RDWR|O_CREAT|O_EXCL,0600);
    if(f<0)die("stream21 open");
    uint64_t count=bytes/PS,base=PAD(sizeof(Head)+count*sizeof(E)),off=base,at=base;
    E* e=calloc(count,sizeof*e);
    uint8_t *encoded=malloc(BATCH21*STRIDE21),*buf=malloc(CHUNK+STRIDE21);
    size_t sz[BATCH21];
    if(!e||!encoded||!buf)die("stream21 alloc");
    size_t used=0;
    double t=now();
    for(uint64_t i=0;i<count;i+=BATCH21){
        size_t n=count-i<BATCH21?count-i:BATCH21;
        #pragma omp parallel for num_threads(workers) schedule(static)
        for(size_t k=0;k<n;k++){
            uint64_t p[W],l[W];
            uint8_t sign[MASK+64];
            uint8_t*d=encoded+k*STRIDE21;
            for(size_t j=0;j<W;j++)p[j]=orig((i+k)*W+j);
            size_t z=encode(p,d,l,sign);
            sz[k]=z;
            memset(d+z,0,PAD(z)-z);
        }
        for(size_t k=0;k<n;k++){
            size_t cap=PAD(sz[k]);
            e[i+k]=(E){
                off,sz[k],cap
            };
            off+=cap;
            memcpy(buf+used,encoded+k*STRIDE21,cap);
            used+=cap;
            if(used>=CHUNK){
                xwrite(f,buf,used,at);
                at+=used;
                used=0;
            }
        }
    }
    if(used)xwrite(f,buf,used,at);
    Head h={
        MAGIC19,bytes,count
    };
    xwrite(f,&h,sizeof h,0);
    xwrite(f,e,count*sizeof*e,sizeof h);
    if(fdatasync(f))die("stream21 sync");
    posix_fadvise(f,0,0,POSIX_FADV_DONTNEED);
    struct stat st;
    if(fstat(f,&st))die("stat");
    printf("init workers=%d bytes=%lu bits=%lu alloc=%lu index=%lu seconds=%.6f\n",workers,bytes,bytes*8,st.st_blocks*512UL,count*sizeof*e,now()-t);
    fflush(stdout);
    close(f);
    free(e);
    free(encoded);
    free(buf);
}
typedef struct{
    uint64_t start,end,bit;
    size_t pos;
    E e;
}
P21;
typedef struct{
    uint64_t start,end;
    size_t a,b;
}
G21;
static int cmp21(const void*a,const void*b){
    uint64_t x=((const P21*)a)->start,y=((const P21*)b)->start;
    return(x>y)-(x<y);
}
static void queued21(S*s,int f,const uint64_t*ix,size_t n,int q,int merge,uint8_t*out){
    double t=now();
    P21 *p=malloc(n*sizeof*p);
    G21*g=malloc(n*sizeof*g);
    if(!p||!g)die("plan alloc");
    for(size_t i=0;i<n;i++){
        E e=s->e[ix[i]/(PS*8)];
        p[i]=(P21){
            e.off&~4095ULL,(e.off+e.n+4095)&~4095ULL,ix[i],i,e
        };
    }
    if(merge)qsort(p,n,sizeof*p,cmp21);
    size_t ng=0;
    for(size_t i=0;i<n;i++){
        if(merge&&ng&&p[i].start<=g[ng-1].end&&p[i].end-g[ng-1].start<=RANGE21){
            if(p[i].end>g[ng-1].end)g[ng-1].end=p[i].end;
            g[ng-1].b=i+1;
        }else g[ng++]=(G21){
            p[i].start,p[i].end,i,i+1
        };
    }
    aio_context_t ctx=0;
    if(syscall(SYS_io_setup,q,&ctx))die("io_setup");
    struct iocb *cb=calloc(q,sizeof*cb),**ptr=calloc(q,sizeof*ptr);
    struct io_event*ev=calloc(q,sizeof*ev);
    uint8_t**buf=calloc(q,sizeof*buf);
    if(!cb||!ptr||!ev||!buf)die("aio alloc");
    for(int j=0;j<q;j++)if(posix_memalign((void**)&buf[j],4096,RANGE21+4096))die("aio buffer");
    uint64_t traffic=0;
    for(size_t base=0;base<ng;base+=q){
        int m=ng-base<q?ng-base:q;
        for(int j=0;j<m;j++){
            G21*a=g+base+j;
            cb[j]=(struct iocb){
                .aio_data=j,.aio_lio_opcode=IOCB_CMD_PREAD,.aio_fildes=f,.aio_buf=(uintptr_t)buf[j],.aio_nbytes=a->end-a->start,.aio_offset=a->start
            };
            ptr[j]=cb+j;
        }
        int sent=0,got=0;
        while(got<m){
            if(sent<m){
                long r=syscall(SYS_io_submit,ctx,m-sent,ptr+sent);
                if(r>0)sent+=r;
                else if(r<0&&errno!=EAGAIN&&errno!=EINTR)die("io_submit");
            }
            if(sent==got)continue;
            long r=syscall(SYS_io_getevents,ctx,1,sent-got,ev,NULL);
            if(r<0&&errno==EINTR)continue;
            if(r<=0)die("io_getevents");
            for(int a=0;a<r;a++){
                int j=ev[a].data;
                G21*h=g+base+j;
                if(ev[a].res<0){
                    errno=-ev[a].res;
                    die("aio read");
                }
                size_t z=ev[a].res;
                traffic+=z;
                for(size_t k=h->a;k<h->b;k++){
                    size_t shift=p[k].e.off-h->start;
                    if(shift+p[k].e.n>z){
                        fprintf(stderr,"short aio\n");
                        exit(3);
                    }
                    out[p[k].pos]=encodedbit(buf[j]+shift,p[k].bit%(PS*8));
                }
            }
            got+=r;
        }
    }
    if(syscall(SYS_io_destroy,ctx))die("destroy");
    for(int j=0;j<q;j++)free(buf[j]);
    free(buf);
    free(cb);
    free(ptr);
    free(ev);
    free(p);
    free(g);
    double dt=now()-t;
    for(size_t i=0;i<n;i++)if(out[i]!=((orig(ix[i]/64)>>(ix[i]%64))&1))exit(3);
    printf("queued depth=%d merge=%d reads=%zu requests=%zu seconds=%.6f reads_per_s=%.2f submitted_read_bytes=%lu errors=0\n",q,merge,n,ng,dt,n/dt,traffic);
    fflush(stdout);
}
int main(int argc,char**argv){
    if(argc<4)return 2;
    const char*op=argv[1],*path=argv[3];
    uint64_t bytes=strtoull(argv[2],0,10)<<20;
    if(!bytes||bytes%PS)return 2;
    setenv("V9_ENTROPY","1",1);
    if(!strcmp(op,"init")){
        stream21(path,bytes,argc>4?atoi(argv[4]):4);
        return 0;
    }
    S*s=v19_open(path,bytes,0,4UL<<20);
    size_t n=12000;
    uint64_t*ix=malloc(n*8);
    uint8_t*out=malloc(n);
    if(!ix||!out)die("request alloc");
    if(!strcmp(op,"read")){
        int f=open(path,O_RDONLY|O_DIRECT);
        if(f<0)die("direct open");
        int hot=argc>4?atoi(argv[4]):0;
        for(size_t i=0;i<n;i++)ix[i]=hot&&i%5?((mix(i+371)%64)*(PS*8)+mix(i+342)%(PS*8)):mix(i+89712)%(bytes*8);
        for(int r=0;r<2;r++){
            printf("trial=%d hotspot=%d\n",r,hot);
            cold(s,f,ix,n,64,out);
            queued21(s,f,ix,n,32,0,out);
            queued21(s,f,ix,n,64,1,out);
            queued21(s,f,ix,n,128,1,out);
        }
        close(f);
    }else if(!strcmp(op,"write")){
        size_t m=4000;
        for(size_t i=0;i<m;i++)ix[i]=mix(i+12354789)%(bytes*8);
        ix[0]=0;
        ix[1]=bytes*8-1;
        ix[2]=ix[3];
        double t=now();
        v19_bits(s,1,ix,m,out);
        v19_sync(s);
        double dt=now()-t;
        printf("write flips=%zu seconds=%.6f flips_per_s=%.2f direct=%lu fallback=%lu submitted_write_bytes=%lu\n",m,dt,m/dt,s->direct,s->fallback,s->traffic);
    }else return 2;
    v19_close(s);
    free(ix);
    free(out);
    return 0;
}
