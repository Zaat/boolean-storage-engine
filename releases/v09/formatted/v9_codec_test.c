#define BLOCK_SHIFT 16
#define main engine_main
#include "hybrid_v9.c"
#undef main
int main(void){
    setenv("V9_ENTROPY","1",1);
    uint64_t *p=malloc(BLK),*ref=malloc(BLK),*lit=malloc(BLK);
    uint8_t *out=malloc(BLK+64),*sign=malloc(MASK+64);
    unsigned counts[4]={
        0
    };
    unsigned trials=0;
    for(int missing=-1;missing<4;missing++)for(int rep=0;rep<64;rep++){
        for(size_t j=0;j<W;j++){
            uint64_t x=mix((uint64_t)rep*W+j),v=x;
            if(missing>=0){
                unsigned low=x&3;
                if(low==(unsigned)missing)low=(low+1)%4;
                v=(x&~3ULL)|low;
            }
            if(rep==0)v=0;
            else if(rep==1)v=UINT64_MAX;
            else if(rep<50 && (x>>8)%100<(unsigned)(rep*2))v=(x&128)?0:UINT64_MAX;
            ref[j]=v;
        }
        size_t n=encode(ref,out,lit,sign);
        counts[((uint32_t*)out)[0]]++;
        decode(out,p);
        if(memcmp(p,ref,BLK))return 1;
        for(int pass=0;pass<2;pass++){
            if(invert_encoded(out)!=n)return 2;
            for(size_t j=0;j<W;j++)ref[j]=~ref[j];
            decode(out,p);
            if(memcmp(p,ref,BLK))return 3;
        }
        trials++;
    }
    printf("trials=%u block_bytes=%lu roundtrips=%u modes_raw=%u modes_mask=%u modes_constant=%u modes_entropy=%u errors=0\n",trials,BLK,trials*3,counts[0],counts[1],counts[2],counts[3]);
    return 0;
}
