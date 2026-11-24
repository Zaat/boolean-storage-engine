/* Indexed access to the packed bulk layout. Single writer, ephemeral benchmark. */
#ifndef TESTREADS
#define TESTREADS 20000
#endif
#ifndef TESTWRITES
#define TESTWRITES 2000
#endif
static uint64_t *relocated;
static uint32_t *newsize;
static _Thread_local uint8_t *pointbuf;
static _Thread_local uint8_t *pointtmp,*pointsign;
static _Thread_local uint64_t *pointpage,*pointlit;
static Group *blockgroup(uint64_t k){
    return groups+(k<ramblocks?dg+k/batchn:(k-ramblocks)/batchn);
}
static void pointget(uint64_t k,uint64_t *page){
    Group *g=blockgroup(k);
    size_t n=newsize[k]?newsize[k]:sizes[k];
    if(relocated[k]){
        size_t a=(n+4095)&~4095UL;
        io(pointbuf,a,relocated[k],0);
        decode(pointbuf,page);
    }
    else if(k<ramblocks){
        decode(g->mem+positions[k],page);
    }
    else{
        uint64_t o=g->off+positions[k],start=o&~4095ULL;
        size_t shift=o-start,len=(shift+n+4095)&~4095UL;
        io(pointbuf,len,start,0);
        decode(pointbuf+shift,page);
    }
}
// Read encoded block with its surrounding sectors; return the actual encoded payload.
static uint8_t *pointencoded(uint64_t k,uint64_t *start,size_t *shift){
    Group *g=blockgroup(k);
    size_t n=newsize[k]?newsize[k]:sizes[k];
    if(!relocated[k]&&k<ramblocks){
        *start=UINT64_MAX;
        *shift=0;
        return g->mem+positions[k];
    }
    uint64_t o=relocated[k]?relocated[k]:g->off+positions[k];
    *start=o&~4095ULL;
    *shift=o-*start;
    size_t len=(*shift+n+4095)&~4095UL;
    io(pointbuf,len,*start,0);
    return pointbuf+*shift;
}
static size_t tagrank(const uint8_t *tag,size_t word){
    size_t rank=0,n=word/4,i=0;
    for(;i+8<=n;i+=8){
        uint64_t v=ld64(tag+i);
        rank+=__builtin_popcountll((v|(v>>1))&0x5555555555555555ULL);
    }
    for(;i<n;i++){
        unsigned v=tag[i];
        rank+=__builtin_popcount((v|(v>>1))&0x55);
    }
    unsigned v=tag[n]&((1U<<(2*(word%4)))-1);
    return rank+__builtin_popcount((v|(v>>1))&0x55);
}
static size_t maskrank(const uint8_t *mask,size_t word){
    size_t rank=0,n=word/8,i=0;
    for(;i+8<=n;i+=8)rank+=__builtin_popcountll(ld64(mask+i));
    for(;i<n;i++)rank+=__builtin_popcount(mask[i]);
    return rank+__builtin_popcount(mask[n]&((1U<<(word%8))-1));
}
static unsigned pointreadbit(uint64_t k,size_t local){
    uint64_t start;
    size_t shift;
    uint8_t *p=pointencoded(k,&start,&shift);
    uint32_t h[4];
    memcpy(h,p,16);
    size_t word=local/64,b=local%64;
    uint8_t *tag=p+16;
    if(h[0]==0)return (tag[local/8]>>(local%8))&1;
    if(h[0]==2)return h[1];
    if(h[0]==3){
        unsigned code=(tag[word/4]>>(2*(word%4)))&3;
        size_t r=tagrank(tag,word);
        if(!code){
            size_t u=word-r;
            return (tag[2*MASK+u/8]>>(u%8))&1;
        }
        if(b<2){
            unsigned z=code<=h[3]?code-1:code;
            return (z>>b)&1;
        }
        size_t off=(16+2*MASK+h[2]+7)&~7UL;
        size_t q=r/4*248+(r/4<h[1]/4?(r%4)*62:(r%4)*64)+b-2;
        return (p[off+q/8]>>(q%8))&1;
    }
    size_t r=maskrank(tag,word);
    if(!(tag[word/8]&(1U<<(word%8)))){
        size_t u=word-r;
        return (tag[MASK+u/8]>>(u%8))&1;
    }
    size_t off=(16+MASK+h[2]+7)&~7UL;
    return (p[off+r*8+b/8]>>(b%8))&1;
}
// Fetch metadata and only the sector containing the requested bit.
static unsigned sectorreadbit(uint64_t k,size_t local){
    Group *g=blockgroup(k);
    if(!relocated[k]&&k<ramblocks)return pointreadbit(k,local);
    uint64_t o=relocated[k]?relocated[k]:g->off+positions[k],start=o&~4095ULL;
    size_t shift=o-start,n=newsize[k]?newsize[k]:sizes[k];
    size_t head=16+3*MASK;
    if(head>n)head=n;
    size_t len=(shift+head+4095)&~4095UL;
    io(pointbuf,len,start,0);
    uint8_t *p=pointbuf+shift,*tag=p+16;
    uint32_t h[4];
    memcpy(h,p,16);
    size_t word=local/64,b=local%64,off,bit;
    if(h[0]==2)return h[1];
    if(h[0]==0){
        off=16+local/8;
        bit=local%8;
    }
    else if(h[0]==3){
        unsigned code=(tag[word/4]>>(2*(word%4)))&3;
        size_t r=tagrank(tag,word);
        if(!code){
            size_t u=word-r;
            off=16+2*MASK+u/8;
            bit=u%8;
        }else if(b<2){
            unsigned z=code<=h[3]?code-1:code;
            return (z>>b)&1;
        }else{
            size_t q=r/4*248+(r/4<h[1]/4?(r%4)*62:(r%4)*64)+b-2;
            off=((16+2*MASK+h[2]+7)&~7UL)+q/8;
            bit=q%8;
        }
    }
    else{
        size_t r=maskrank(tag,word);
        if(!(tag[word/8]&(1U<<(word%8)))){
            size_t u=word-r;
            off=16+MASK+u/8;
            bit=u%8;
        }else{
            off=((16+MASK+h[2]+7)&~7UL)+r*8+b/8;
            bit=b%8;
        }
    }
    if(shift+off<len)return (p[off]>>bit)&1;
    uint64_t target=o+off;
    io(pointbuf,4096,target&~4095ULL,0);
    return (pointbuf[target%4096]>>bit)&1;
}
static unsigned read_selected(uint64_t k,size_t local){
    return getenv("V12_SECTOR")?sectorreadbit(k,local):pointreadbit(k,local);
}
// Directly change a stored literal bit when the representation is stable. No overlay or inversion flag.
static int pointflipfast(uint64_t k,size_t local){
    uint64_t start;
    size_t shift;
    uint8_t *p=pointencoded(k,&start,&shift);
    uint32_t h[4];
    memcpy(h,p,16);
    size_t word=local/64,b=local%64,off;
    unsigned m;
    uint8_t *tag=p+16;
    if(h[0]==0){
        off=16+local/8;
        m=1U<<(local%8);
    }
    else if(h[0]==1){
        if(!(tag[word/8]&(1U<<(word%8))))return 0;
        size_t r=maskrank(tag,word);
        off=((16+MASK+h[2]+7)&~7UL)+r*8+b/8;
        m=1U<<(b%8);
    }
    else if(h[0]==3){
        unsigned code=(tag[word/4]>>(2*(word%4)))&3;
        if(!code)return 0;
        if(b<2){
            unsigned z=code<=h[3]?code-1:code;
            z^=1U<<b;
            if(z==h[3])return 0;
            unsigned nc=z<h[3]?z+1:z;
            off=16+word/4;
            m=(code^nc)<<(2*(word%4));
        }else{
            size_t r=tagrank(tag,word);
            size_t q=r/4*248+(r/4<h[1]/4?(r%4)*62:(r%4)*64)+b-2;
            off=((16+2*MASK+h[2]+7)&~7UL)+q/8;
            m=1U<<(q%8);
        }
    }
    else return 0;
    p[off]^=m;
    if(start!=UINT64_MAX){
        size_t sector=(shift+off)&~4095UL;
        io(pointbuf+sector,4096,start+sector,1);
    }
    return 1;
}
static void pointput(uint64_t k,uint64_t *page){
    size_t n=encode(page,pointtmp,pointlit,pointsign);
    Group *g=blockgroup(k);
    if(!relocated[k] && n<=sizes[k]){
        if(k<ramblocks)memcpy(g->mem+positions[k],pointtmp,n);
        else{
            uint64_t o=g->off+positions[k],start=o&~4095ULL;
            size_t shift=o-start,len=(shift+sizes[k]+4095)&~4095UL;
            io(pointbuf,len,start,0);
            memcpy(pointbuf+shift,pointtmp,n);
            io(pointbuf,len,start,1);
        }
    }else{
        size_t len=(n+4095)&~4095UL;
        uint64_t o=relocated[k];
        if(!o || len>((newsize[k]+4095)&~4095UL)){
            o=atomic_fetch_add(&fileend,len);
            if(o+len>limit){
                fprintf(stderr,"random relocation capacity exceeded\n");
                exit(5);
            }
        }
        memset(pointbuf,0,len);
        memcpy(pointbuf,pointtmp,n);
        io(pointbuf,len,o,1);
        relocated[k]=o;
    }
    newsize[k]=n;
}
static atomic_ulong prnext,prerr,prsum;
static void *pointreader(void *arg){
    uint64_t *page;
    if(posix_memalign((void**)&pointbuf,4096,BLK+12288)||posix_memalign((void**)&page,64,BLK))die("reader alloc");
    unsigned long e=0,ck=0;
    for(;;){
        uint64_t j=atomic_fetch_add(&prnext,1);
        if(j>=TESTREADS)break;
        uint64_t bit=mix(j+9234567)%(blocks*BLK*8),k=bit/(BLK*8),local=bit%(BLK*8);
        unsigned v=getenv("V11_FAST")?read_selected(k,local):(pointget(k,page),(page[local/64]>>(local%64))&1);
        e+=v!=((~orig(bit/64)>>(bit%64))&1);
        ck+=v;
    }
    atomic_fetch_add(&prerr,e);
    atomic_fetch_add(&prsum,ck);
    free(pointbuf);
    free(page);
    return NULL;
}
static pthread_mutex_t *glocks;
static uint64_t keys[TESTWRITES],bits[TESTWRITES];
static atomic_uint wf;
static void allocpoint(void){
    if(posix_memalign((void**)&pointbuf,4096,BLK+12288)||posix_memalign((void**)&pointtmp,64,BLK+64)||posix_memalign((void**)&pointpage,64,BLK)||posix_memalign((void**)&pointlit,64,BLK)||posix_memalign((void**)&pointsign,64,MASK+64))die("point alloc");
}
static void *pointwriter(void *arg){
    allocpoint();
    unsigned f=0;
    for(;;){
        uint64_t j=atomic_fetch_add(&prnext,1);
        if(j>=TESTWRITES)break;
        uint64_t k=keys[j],local=bits[j];
        pthread_mutex_t *lock=glocks+(blockgroup(k)-groups);
        pthread_mutex_lock(lock);
        if(getenv("V11_FAST")&&pointflipfast(k,local))f++;
        else{
            pointget(k,pointpage);
            pointpage[local/64]^=1ULL<<(local%64);
            pointput(k,pointpage);
        }
        pthread_mutex_unlock(lock);
    }
    atomic_fetch_add(&wf,f);
    free(pointbuf);
    free(pointtmp);
    free(pointpage);
    free(pointlit);
    free(pointsign);
    return NULL;
}
static void pointtest(){
    relocated=calloc(blocks,sizeof(*relocated));
    newsize=calloc(blocks,sizeof(*newsize));
    if(!relocated||!newsize)die("point index");
    if(posix_memalign((void**)&pointbuf,4096,BLK+12288)||posix_memalign((void**)&pointtmp,64,BLK+64)||posix_memalign((void**)&pointpage,64,BLK)||posix_memalign((void**)&pointlit,64,BLK)||posix_memalign((void**)&pointsign,64,MASK+64))die("point alloc");
    uint64_t e=0,ck=0;
    atomic_store(&readbytes,0);
    atomic_store(&written,0);
    double t=now();
    for(unsigned j=0;j<TESTREADS;j++){
        uint64_t bit=mix(j+123456)%(blocks*BLK*8),k=bit/(BLK*8),local=bit%(BLK*8);
        unsigned v=getenv("V11_FAST")?read_selected(k,local):(pointget(k,pointpage),(pointpage[local/64]>>(local%64))&1);
        unsigned expected=(~orig(bit/64)>>(bit%64))&1;
        e+=v!=expected;
        ck+=v;
    }
    double dt=now()-t;
    printf("point_reads=%d seconds=%.6f reads_per_s=%.2f read_bytes=%lu errors=%lu checksum=%lu\n",TESTREADS,dt,TESTREADS/dt,(unsigned long)readbytes,e,ck);
    fflush(stdout);
    int maxread=getenv("V12_MAX_READERS")?atoi(getenv("V12_MAX_READERS")):8;
    if(maxread<4||maxread>64)exit(2);
    for(int w=4;w<=maxread;w*=2){
        pthread_t th[64];
        atomic_store(&prnext,0);
        atomic_store(&prerr,0);
        atomic_store(&prsum,0);
        atomic_store(&readbytes,0);
        t=now();
        for(int a=0;a<w;a++)if(pthread_create(&th[a],0,pointreader,0))die("reader pthread");
        for(int a=0;a<w;a++)pthread_join(th[a],0);
        dt=now()-t;
        printf("parallel_point_reads=%d workers=%d seconds=%.6f reads_per_s=%.2f read_bytes=%lu errors=%lu checksum=%lu\n",TESTREADS,w,dt,TESTREADS/dt,(unsigned long)readbytes,(unsigned long)prerr,(unsigned long)prsum);
        fflush(stdout);
        e+=prerr;
    }
    glocks=calloc(ng,sizeof(*glocks));
    if(!glocks)die("locks");
    for(size_t g=0;g<ng;g++)pthread_mutex_init(glocks+g,NULL);
    for(unsigned j=0;j<TESTWRITES;j++){
        uint64_t bit=mix(j+789012)%(blocks*BLK*8);
        keys[j]=bit/(BLK*8);
        bits[j]=bit%(BLK*8);
    }
    int nw=getenv("V12_WRITERS")?atoi(getenv("V12_WRITERS")):1;
    if(nw<1||nw>64)exit(2);
    pthread_t wt[64];
    atomic_store(&prnext,0);
    atomic_store(&wf,0);
    atomic_store(&readbytes,0);
    atomic_store(&written,0);
    t=now();
    for(int j=0;j<nw;j++)if(pthread_create(wt+j,NULL,pointwriter,NULL))die("writer");
    for(int j=0;j<nw;j++)pthread_join(wt[j],NULL);
    unsigned fast=wf;
    if(fdatasync(fd))die("point sync");
    dt=now()-t;
    printf("point_writes=%d workers=%d seconds=%.6f updates_per_s=%.2f read_bytes=%lu write_bytes=%lu\n",TESTWRITES,nw,dt,TESTWRITES/dt,(unsigned long)readbytes,(unsigned long)written);
    fflush(stdout);
    unsigned unique=0,rel=0;
    for(unsigned j=0;j<TESTWRITES;j++){
        int seen=0;
        for(unsigned a=0;a<j;a++)if(keys[a]==keys[j]){
            seen=1;
            break;
        }
        if(seen)continue;
        unique++;
        uint64_t k=keys[j];
        rel+=relocated[k]!=0;
        pointget(k,pointpage);
        for(size_t w=0;w<W;w++)pointlit[w]=~orig(k*W+w);
        for(unsigned a=j;a<TESTWRITES;a++)if(keys[a]==k)pointlit[bits[a]/64]^=1ULL<<(bits[a]%64);
        for(size_t w=0;w<W;w++)e+=pointlit[w]!=pointpage[w];
    }
    if(getenv("V12_FULL_POST")){
        double vt=now();
        uint8_t *buf;
        if(posix_memalign((void**)&buf,4096,batchn*(BLK+4096)))die("verify buf");
        int64_t *head=malloc(blocks*sizeof(*head)),*next=malloc(TESTWRITES*sizeof(*next));
        if(!head||!next)die("verify index");
        for(uint64_t k=0;k<blocks;k++)head[k]=-1;
        for(int j=0;j<TESTWRITES;j++){
            next[j]=head[keys[j]];
            head[keys[j]]=j;
        }
        uint64_t posterr=0;
        for(uint64_t gi=0;gi<ng;gi++){
            Group *g=groups+gi;
            int inram=gi>=dg;
            uint64_t ix=inram?(gi-dg)*batchn:ramblocks+gi*batchn,lim=inram?ramblocks:blocks;
            uint64_t count=lim-ix<batchn?lim-ix:batchn;
            if(!inram)io(buf,g->len,g->off,0);
            for(uint64_t a=0;a<count;a++){
                uint64_t k=ix+a;
                if(relocated[k])pointget(k,pointpage);
                else decode((inram?g->mem:buf)+positions[k],pointpage);
                for(size_t w=0;w<W;w++)pointlit[w]=~orig(k*W+w);
                for(int64_t j=head[k];j>=0;j=next[j])pointlit[bits[j]/64]^=1ULL<<(bits[j]%64);
                for(size_t w=0;w<W;w++)posterr+=pointlit[w]!=pointpage[w];
            }
        }
        e+=posterr;
        printf("post_full_bits=%lu seconds=%.6f errors=%lu\n",blocks*BLK*8,now()-vt,posterr);
        free(buf);
        free(head);
        free(next);
    }
    printf("point_verified_pages=%u relocated=%u point_errors=%lu point_index_bytes=%lu direct_flips=%u\n",unique,rel,e,blocks*(sizeof(uint64_t)+sizeof(uint32_t)),fast);
    fflush(stdout);
    atomic_fetch_add(&errors,e);
}
