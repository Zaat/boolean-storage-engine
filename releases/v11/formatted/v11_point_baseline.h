/* Indexed access to the packed bulk layout. Single writer, ephemeral benchmark. */
#define TESTREADS 20000
#define TESTWRITES 500
static uint64_t *relocated;
static uint32_t *newsize;
static _Thread_local uint8_t *pointbuf;
static uint8_t *pointtmp,*pointsign;
static uint64_t *pointpage,*pointlit;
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
        pointget(k,page);
        unsigned v=(page[local/64]>>(local%64))&1;
        e+=v!=((~orig(bit/64)>>(bit%64))&1);
        ck+=v;
    }
    atomic_fetch_add(&prerr,e);
    atomic_fetch_add(&prsum,ck);
    free(pointbuf);
    free(page);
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
        pointget(k,pointpage);
        unsigned v=(pointpage[local/64]>>(local%64))&1;
        unsigned expected=(~orig(bit/64)>>(bit%64))&1;
        e+=v!=expected;
        ck+=v;
    }
    double dt=now()-t;
    printf("point_reads=%d seconds=%.6f reads_per_s=%.2f read_bytes=%lu errors=%lu checksum=%lu\n",TESTREADS,dt,TESTREADS/dt,(unsigned long)readbytes,e,ck);
    fflush(stdout);
    for(int w=4;w<=8;w*=2){
        pthread_t th[8];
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
    uint64_t keys[TESTWRITES],bits[TESTWRITES];
    atomic_store(&readbytes,0);
    atomic_store(&written,0);
    t=now();
    for(unsigned j=0;j<TESTWRITES;j++){
        uint64_t bit=mix(j+789012)%(blocks*BLK*8),k=bit/(BLK*8),local=bit%(BLK*8);
        keys[j]=k;
        bits[j]=local;
        pointget(k,pointpage);
        pointpage[local/64]^=1ULL<<(local%64);
        pointput(k,pointpage);
    }
    if(fdatasync(fd))die("point sync");
    dt=now()-t;
    printf("point_writes=%d seconds=%.6f updates_per_s=%.2f read_bytes=%lu write_bytes=%lu\n",TESTWRITES,dt,TESTWRITES/dt,(unsigned long)readbytes,(unsigned long)written);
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
    printf("point_verified_pages=%u relocated=%u point_errors=%lu point_index_bytes=%lu\n",unique,rel,e,blocks*(sizeof(uint64_t)+sizeof(uint32_t)));
    fflush(stdout);
    atomic_fetch_add(&errors,e);
}
