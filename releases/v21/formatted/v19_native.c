// Single-owner native packed store; clean-sync persistence, NOT crash atomic.
#define BLOCK_SHIFT 14
#define main v18_benchmark_main
#include "hybrid_v18.c"
#undef main
#define PS BLK
#define NONE UINT64_MAX
#define PAD(n) (((n)+7)&~7UL)
typedef struct {
    uint64_t off;
    uint32_t n,cap;
}
E;
typedef struct {
    uint64_t key;
    uint32_t n,lo,hi;
    _Alignas(8) uint8_t data[PS+128];
}
CSlot;
typedef struct {
    uint64_t off,len;
}
V19Hole;
typedef struct {
    uint64_t magic,bytes,count;
}
Head;
#define MAGIC19 0x0039314b43415056ULL
// This implementation is single threaded per shard. Errors fail closed via process exit.
typedef struct {
    int fd;
    uint64_t bytes,count,base,end;
    E *e;
    uint8_t **ram;
    uint64_t ram_bytes,ram_count;
    V19Hole *holes;
    size_t hn,hcap;
    CSlot *c;
    size_t cn;
    uint64_t hits,misses,flushes,traffic,reused,compacts,direct,fallback;
    uint64_t page[W],lit[W];
    uint8_t tmp[PS+64],sign[MASK+64];
}
S;
static void nread(S*s,void*p,size_t n,uint64_t o){
    while(n){
        ssize_t r=pread(s->fd,p,n,o);
        if(r<0&&errno==EINTR)continue;
        if(r<=0)die("v19 pread");
        p=(char*)p+r;
        o+=r;
        n-=r;
    }
}
static void nwrite(S*s,const void*p,size_t n,uint64_t o){
    s->traffic+=n;
    while(n){
        ssize_t r=pwrite(s->fd,p,n,o);
        if(r<0&&errno==EINTR)continue;
        if(r<=0)die("v19 pwrite");
        p=(const char*)p+r;
        o+=r;
        n-=r;
    }
}
static void addhole(S*s,uint64_t o,uint64_t n){
    if(!n)return;
    if(s->hn==s->hcap){
        s->hcap=s->hcap?2*s->hcap:256;
        s->holes=realloc(s->holes,s->hcap*sizeof(V19Hole));
        if(!s->holes)die("holes");
    }
    s->holes[s->hn++]=(V19Hole){
        o,n
    };
}
static uint64_t take(S*s,size_t n){
    size_t best=s->hn;
    for(size_t i=0;i<s->hn;i++)if(s->holes[i].len>=n&&(best==s->hn||s->holes[i].len<s->holes[best].len)){
        best=i;
        if(s->holes[i].len==n)break;
    }
    if(best==s->hn){
        uint64_t o=s->end;
        s->end+=n;
        return o;
    }
    V19Hole*h=s->holes+best;
    uint64_t o=h->off;
    h->off+=n;
    h->len-=n;
    if(!h->len)*h=s->holes[--s->hn];
    s->reused+=n;
    return o;
}
typedef struct {
    uint64_t off,i;
}
Order;
static int cmpoff(const void*a,const void*b){
    uint64_t x=((const Order*)a)->off,y=((const Order*)b)->off;
    return (x>y)-(x<y);
}
static void layout(S*s,int compact){
    Order *order=malloc(s->count*sizeof(*order));
    if(!order)die("layout");
    size_t count=0;
    for(uint64_t i=0;i<s->count;i++)if(!s->ram[i])order[count++]=(Order){
        s->e[i].off,i
    };
    qsort(order,count,sizeof(*order),cmpoff);
    s->hn=0;
    uint64_t cur=s->base;
    for(size_t j=0;j<count;j++){
        E*e=s->e+order[j].i;
        if(e->off<cur||e->n<16||e->n>PS+16||e->cap!=PAD(e->n)||e->off>s->end||e->cap>s->end-e->off){
            fprintf(stderr,"invalid extent\n");
            exit(2);
        }
        if(compact&&e->off!=cur){
            nread(s,s->tmp,e->cap,e->off);
            nwrite(s,s->tmp,e->cap,cur);
            e->off=cur;
        }else if(e->off>cur)addhole(s,cur,e->off-cur);
        cur=e->off+e->cap;
    }
    free(order);
    if(cur<s->end){
        if(ftruncate(s->fd,cur))die("truncate");
        s->end=cur;
    }
    if(compact)s->compacts++;
}
static void store(S*s,CSlot*c){
    if(c->key==NONE||c->lo==UINT32_MAX)return;
    uint64_t i=c->key;
    E*e=s->e+i;
    size_t cap=PAD(c->n);
    if(s->ram[i]){
        uint8_t*p=realloc(s->ram[i],cap);
        if(!p)die("ram resize");
        s->ram[i]=p;
        s->ram_bytes+=cap;
        s->ram_bytes-=e->cap;
        memcpy(p,c->data,cap);
        e->n=c->n;
        e->cap=cap;
    }else if(c->n==e->n&&cap==e->cap&&c->hi<=c->n){
        nwrite(s,c->data+c->lo,c->hi-c->lo,e->off+c->lo);
    }else{
        if(cap>e->cap){
            uint64_t o=take(s,cap);
            addhole(s,e->off,e->cap);
            e->off=o;
        }else if(cap<e->cap)addhole(s,e->off+cap,e->cap-cap);
        memset(c->data+c->n,0,cap-c->n);
        nwrite(s,c->data,cap,e->off);
        e->n=c->n;
        e->cap=cap;
    }
    c->lo=UINT32_MAX;
    c->hi=0;
    s->flushes++;
}
static CSlot*slot(S*s,uint64_t i){
    CSlot*c=s->c+i%s->cn;
    if(c->key==i){
        s->hits++;
        return c;
    }
    s->misses++;
    store(s,c);
    E*e=s->e+i;
    c->key=i;
    c->n=e->n;
    c->lo=UINT32_MAX;
    c->hi=0;
    memset(c->data+e->n,0,64);
    if(s->ram[i])memcpy(c->data,s->ram[i],e->n);
    else nread(s,c->data,e->n,e->off);
    return c;
}
static void flush_all(S*s){
    for(size_t j=0;j<s->cn;j++)store(s,s->c+j);
}
static void recode(S*s,CSlot*c){
    c->n=encode(s->page,c->data,s->lit,s->sign);
    memset(c->data+c->n,0,64);
    c->lo=0;
    c->hi=c->n;
}
static void invalidate(S*s){
    flush_all(s);
    for(size_t j=0;j<s->cn;j++)s->c[j].key=NONE;
}
void *v19_open(const char*path,uint64_t n,int create,size_t budget){
    if(!n||n%PS||n>UINT64_MAX/8)return NULL;
    S*s=calloc(1,sizeof(*s));
    if(!s)die("store");
    s->bytes=n;
    s->count=n/PS;
    s->base=PAD(sizeof(Head)+s->count*sizeof(E));
    s->e=calloc(s->count,sizeof(E));
    s->ram=calloc(s->count,sizeof(void*));
    s->cn=budget/sizeof(CSlot);
    if(!s->cn)s->cn=1;
    s->c=calloc(s->cn,sizeof(CSlot));
    if(!s->e||!s->ram||!s->c)die("store arrays");
    for(size_t j=0;j<s->cn;j++)s->c[j].key=NONE;
    s->fd=open(path,O_RDWR|(create?O_CREAT|O_EXCL:0),0600);
    if(s->fd<0)die("open store");
    if(create){
        size_t len=encode(s->page,s->tmp,s->lit,s->sign);
        s->end=s->base;
        for(uint64_t i=0;i<s->count;i++){
            s->e[i]=(E){
                s->end,len,PAD(len)
            };
            nwrite(s,s->tmp,PAD(len),s->end);
            s->end+=PAD(len);
        }
    }else{
        Head h;
        nread(s,&h,sizeof h,0);
        if(h.magic!=MAGIC19||h.bytes!=n||h.count!=s->count)exit(2);
        nread(s,s->e,s->count*sizeof(E),sizeof h);
        struct stat st;
        if(fstat(s->fd,&st))die("stat");
        s->end=st.st_size;
        layout(s,0);
    }
    return s;
}
void v19_put(S*s,uint64_t o,const uint8_t*p,size_t n){
    if(o>s->bytes||n>s->bytes-o)exit(2);
    while(n){
        size_t j=o%PS,k=PS-j;
        if(k>n)k=n;
        CSlot*c=slot(s,o/PS);
        if(j||k!=PS)decode(c->data,s->page);
        memcpy((uint8_t*)s->page+j,p,k);
        recode(s,c);
        o+=k;
        p+=k;
        n-=k;
    }
}
void v19_read(S*s,uint64_t o,uint8_t*p,size_t n){
    if(o>s->bytes||n>s->bytes-o)exit(2);
    while(n){
        size_t j=o%PS,k=PS-j;
        if(k>n)k=n;
        CSlot*c=slot(s,o/PS);
        decode(c->data,s->page);
        memcpy(p,(uint8_t*)s->page+j,k);
        o+=k;
        p+=k;
        n-=k;
    }
}
// Sort by page, keep original positions for reads and duplicate-flip parity.
typedef struct {
    uint64_t bit;
    uint32_t pos;
}
Req;
static int reqcmp(const void*a,const void*b){
    uint64_t x=((const Req*)a)->bit/(PS*8),y=((const Req*)b)->bit/(PS*8);
    return (x>y)-(x<y);
}
void v19_bits(S*s,int flip,const uint64_t*ix,size_t n,uint8_t*out){
    if(n>UINT32_MAX)exit(2);
    Req*r=malloc((n?n:1)*sizeof(*r));
    if(!r)die("requests");
    for(size_t j=0;j<n;j++){
        if(ix[j]>=s->bytes*8)exit(2);
        r[j]=(Req){
            ix[j],j
        };
    }
    qsort(r,n,sizeof(*r),reqcmp);
    int force=getenv("V19_FORCE_RECODE")!=NULL;
    for(size_t a=0;a<n;){
        uint64_t i=r[a].bit/(PS*8);
        size_t b=a+1;
        while(b<n&&r[b].bit/(PS*8)==i)b++;
        CSlot*c=slot(s,i);
        if(!flip){
            if(b-a>32){
                decode(c->data,s->page);
                for(size_t j=a;j<b;j++){
                    size_t k=r[j].bit%(PS*8);
                    out[r[j].pos]=(s->page[k/64]>>(k%64))&1;
                }
            }else for(size_t j=a;j<b;j++)out[r[j].pos]=encodedbit(c->data,r[j].bit%(PS*8));
        }else{
            size_t j=a;
            for(;j<b&&!force;j++){
                size_t off;
                if(!mutate_encoded(c->data,r[j].bit%(PS*8),&off))break;
                s->direct++;
                if(off<c->lo)c->lo=off;
                if(off+1>c->hi)c->hi=off+1;
            }
            if(j<b){
                s->fallback+=b-j;
                decode(c->data,s->page);
                for(;j<b;j++){
                    size_t k=r[j].bit%(PS*8);
                    s->page[k/64]^=1ULL<<(k%64);
                }
                recode(s,c);
            }
        }
        a=b;
    }
    free(r);
}
// Exclusive authoritative compressed pages in RAM; disk extents reclaimed by compaction.
// No persistent checkpoint while RAM tier populated; sync returns all pages to disk.
void v19_tier(S*s,uint64_t pages){
    if(pages>s->count)pages=s->count;
    invalidate(s);
    for(uint64_t i=0;i<s->count;i++){
        E*e=s->e+i;
        if(i<pages&&!s->ram[i]){
            uint8_t*p=malloc(e->cap);
            if(!p)die("tier");
            nread(s,p,e->cap,e->off);
            s->ram[i]=p;
            s->ram_bytes+=e->cap;
            s->ram_count++;
            addhole(s,e->off,e->cap);
            e->off=NONE;
        }else if(i>=pages&&s->ram[i]){
            e->off=take(s,e->cap);
            nwrite(s,s->ram[i],e->cap,e->off);
            free(s->ram[i]);
            s->ram[i]=NULL;
            s->ram_bytes-=e->cap;
            s->ram_count--;
        }
    }
    layout(s,1);
}
void v19_sync(S*s){
    flush_all(s);
    if(s->ram_count)v19_tier(s,0);
    layout(s,0);
    uint64_t freeb=0;
    for(size_t j=0;j<s->hn;j++)freeb+=s->holes[j].len;
    if(freeb>s->end/10&&freeb>65536)layout(s,1);
    Head h={
        MAGIC19,s->bytes,s->count
    };
    nwrite(s,&h,sizeof h,0);
    nwrite(s,s->e,s->count*sizeof(E),sizeof h);
    if(fsync(s->fd))die("sync");
}
void v19_resize(S*s,size_t budget){
    invalidate(s);
    size_t cn=budget/sizeof(CSlot);
    if(!cn)cn=1;
    free(s->c);
    s->cn=cn;
    s->c=calloc(cn,sizeof(CSlot));
    if(!s->c)die("resize");
    for(size_t j=0;j<cn;j++)s->c[j].key=NONE;
}
void v19_info(S*s,uint64_t*out){
    struct stat st;
    if(fstat(s->fd,&st))die("stat");
    uint64_t resident=0;
    for(size_t j=0;j<s->cn;j++)if(s->c[j].key!=NONE)resident+=s->c[j].n;
    uint64_t v[]={
        st.st_blocks*512UL,s->ram_bytes,s->ram_count,s->cn*sizeof(CSlot),s->hits,s->misses,s->flushes,s->traffic,s->reused,s->compacts,s->direct,s->fallback,s->base,resident
    };
    memcpy(out,v,sizeof v);
}
void v19_close(S*s){
    close(s->fd);
    for(uint64_t i=0;i<s->count;i++)free(s->ram[i]);
    free(s->ram);
    free(s->e);
    free(s->holes);
    free(s->c);
    free(s);
}
