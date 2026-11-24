// Experimental 8-byte disk index; valid for 8-byte-aligned extents below 32 GiB.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef struct {
    uint64_t off;
    uint32_t n,cap;
}
E;
typedef struct {
    uint32_t off8;
    uint16_t n,flags;
}
Compact;
_Static_assert(sizeof(E)==16,"old");
_Static_assert(sizeof(Compact)==8,"new");
static int pack(E e,Compact*c){
    if(e.off%8||e.off/8>UINT32_MAX||e.n>UINT16_MAX||e.cap!=((e.n+7)&~7u))return 0;
    *c=(Compact){
        e.off/8,e.n,0
    };
    return 1;
}
static E unpack(Compact c){
    return (E){
        (uint64_t)c.off8*8,c.n,(c.n+7)&~7u
    };
}
int main(int argc,char**argv){
    if(argc!=2)return 2;
    FILE*f=fopen(argv[1],"rb");
    if(!f)return 2;
    uint64_t h[3];
    if(fread(h,sizeof h,1,f)!=1||h[0]!=0x0039314b43415056ULL)return 2;
    uint64_t errors=0,count=0;
    for(uint64_t i=0;i<h[2];i++){
        E e;
        Compact c;
        if(fread(&e,sizeof e,1,f)!=1)return 2;
        if(!pack(e,&c)){
            errors++;
            continue;
        }
        E d=unpack(c);
        errors+=e.off!=d.off||e.n!=d.n||e.cap!=d.cap;
        count++;
    }
    fclose(f);
    printf("entries=%lu old_bytes=%lu compact_bytes=%lu savings_bytes=%lu errors=%lu\n",count,h[2]*sizeof(E),h[2]*sizeof(Compact),h[2]*(sizeof(E)-sizeof(Compact)),errors);
    return errors?3:0;
}
