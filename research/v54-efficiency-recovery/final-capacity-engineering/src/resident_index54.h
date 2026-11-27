/* Native resident index: keep the validated disk layout in RAM.
 * V53 retains E16, V54 keeps E8, without a second expanded array. */
#ifndef RESIDENT_INDEX54_H
#define RESIDENT_INDEX54_H
static void *resident_index;
static E resident_get(size_t i) {
    ck(i<NB,"resident index range");
    if (compact_magic(magic)) {
        E x;
        ck(unpack8(((const E8 *)resident_index)[i], &x),"resident compact decode");
        return x;
    }
    return ((const E *)resident_index)[i];
}
static void resident_allocate(void) {
    ck(resident_index==NULL,"resident already allocated");
    resident_index=malloc(NB*index_width());
    ck(resident_index!=NULL,"resident index allocation");
}
static void resident_set(size_t i,E x) {
    ck(i<NB,"resident set range");
    if(compact_magic(magic)) ck(pack8(x, &((E8 *)resident_index)[i]),"resident compact encode");
    else ((E *)resident_index)[i]=x;
}
static void resident_store(int f) {
    Header h={magic,BITS,BLK,NB};
    io(f,&h,sizeof h,0,1);
    io(f,resident_index,NB*index_width(),sizeof h,1);
}
static void resident_load(int f) {
    Header h; struct stat st;
    io(f,&h,sizeof h,0,0);
    ck(h.magic==magic && h.bits==BITS && h.block_bytes==BLK && h.count==NB && !fstat(f,&st),"resident index header");
    ck(st.st_size>=0 && (!compact_magic(magic) || (uint64_t)st.st_size<=UINT64_C(4294967296)),"resident shard size");
    size_t bytes=NB*index_width();
    ck(index_end()<=(uint64_t)st.st_size,"resident truncated index");
    ck(resident_index!=NULL,"resident index allocated");
    io(f,resident_index,bytes,sizeof h,0);
    uint64_t at=index_end();
    for(size_t i=0;i<NB;i++) {
        E x=resident_get(i); valid_extent(x,st.st_size);
        ck(x.off==at,"resident extent order"); at+=x.cap;
    }
    ck(at==(uint64_t)st.st_size,"resident file length");
}
static void resident_open(int f) {resident_allocate();resident_load(f);}
static void resident_close(void) {free(resident_index);resident_index=NULL;}
#endif
