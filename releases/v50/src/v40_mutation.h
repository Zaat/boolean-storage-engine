#ifndef V40_MUTATION_H
#define V40_MUTATION_H
#include "v40_pool.h"
/* Depends on native codec's tagrank/maskrank and mutate_encoded. */
static inline uint64_t v40_word(const uint8_t *p,size_t word){
    uint32_t h[4];memcpy(h,p,16);const uint8_t*t=p+16;
    if(h[0]==0)return ld64(t+8*word);
    if(h[0]==2)return h[1]?UINT64_MAX:0;
    if(h[0]==1){size_t r=maskrank(t,word);if(!(t[word/8]&(1U<<(word%8)))){size_t u=word-r;return (t[MASK+u/8]>>(u%8)&1)?UINT64_MAX:0;}return ld64(p+((16+MASK+h[2]+7)&~7UL)+8*r);}
    size_t r=tagrank(t,word);unsigned c=(t[word/4]>>(2*(word%4)))&3;
    if(!c){size_t u=word-r;return (t[2*MASK+u/8]>>(u%8)&1)?UINT64_MAX:0;}
    const uint8_t *d=p+((16+2*MASK+h[2]+7)&~7UL)+r/4*31;
    uint64_t hi;if(r/4>=h[1]/4)hi=ld64(d+(r%4)*8);else{size_t bit=(r%4)*62,off=bit/8;unsigned shift=bit%8;size_t count=(62+shift+7)/8;uint64_t a=0;memcpy(&a,d+off,count>8?8:count);hi=a>>shift;if(count>8)hi|=(uint64_t)d[off+8]<<(64-shift);}
    return (hi<<2)|(c<=h[3]?c-1:c);
}
/* return 1=changed encoded byte, 2=authoritative pool update, 0=pool full/no change. */
static inline int v40_flip(V40Pool*pool,uint8_t*block,uint64_t base,size_t local,size_t*changed){uint64_t word=base+local/64,value;if(v40_get(pool,word,&value))return v40_put(pool,word,value^(UINT64_C(1)<<(local%64)))?2:0;if(mutate_encoded(block,local,changed))return 1;value=v40_word(block,local/64)^(UINT64_C(1)<<(local%64));return v40_put(pool,word,value)?2:0;}
static inline uint64_t v40_read_word(const V40Pool*pool,const uint8_t*block,uint64_t base,size_t local_word){uint64_t v;return v40_get(pool,base+local_word,&v)?v:v40_word(block,local_word);}
#endif
