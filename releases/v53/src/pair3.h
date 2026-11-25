/* Native little-endian v1: u32 maximal-run count, Rice3 length stream
 * (unary zeroes, one terminator, 3-bit remainder; length minus 1),
 * then ceil(ceil(count/2)/8) explicit pair-polarity bits, LSB first.
 * Every pair has its own value selector; an odd last run is a singleton.
 * Decoder bounds all stream reads and requires canonical padding. */
#ifndef PAIR3_H
#define PAIR3_H
#define PAIR_BITS (BLK*8UL)
typedef struct {uint8_t *p,*end; uint64_t a; unsigned used;} PairWriter;
/* Batch bytes in a 64-bit accumulator. n <= 27, used < 32. */
static inline int pw_bits(PairWriter *w,uint64_t x,unsigned n){
    w->a|=x<<w->used; w->used+=n;
    if(w->used>=32){if(w->end-w->p<4)return 0;uint32_t v=(uint32_t)w->a;memcpy(w->p,&v,4);w->p+=4;w->a>>=32;w->used-=32;}return 1;
}
static inline int pw_rice(PairWriter*w,unsigned len){unsigned q=(len-1)>>3;while(q>=24){if(!pw_bits(w,0,24))return 0;q-=24;}return pw_bits(w,(UINT64_C(1)|((uint64_t)((len-1)&7)<<1))<<q,q+4);}
/* Enumerate transitions once per input word; no dependent word reload per run. */
static size_t pair3_encode_stats(const uint64_t*p,uint8_t*out,size_t cap,size_t *r6){
    if(cap<6)return 0;PairWriter w={out+4,out+cap,0,0};size_t start=0;uint32_t count=0;unsigned prev=p[0]&1;size_t tokens=0;
    for(size_t j=0;j<PAIR_BITS/64;j++){
        uint64_t x=p[j],t=x^((x<<1)|prev);prev=x>>63;
        while(t){size_t pos=j*64+__builtin_ctzll(t);unsigned len=pos-start;if(!pw_rice(&w,len))return 0;tokens+=(len+31)/32;count++;start=pos;t&=t-1;}
    }
    unsigned len=PAIR_BITS-start;if(!pw_rice(&w,len))return 0;tokens+=(len+31)/32;count++;
    while(w.used){if(w.p==w.end)return 0;*w.p++=(uint8_t)w.a;w.a>>=8;w.used=w.used>=8?w.used-8:0;}
    size_t pairs=(count+1)/2,s=(pairs+7)/8;if((size_t)(w.end-w.p)<s)return 0;
    /* Maximal alternating runs have identical first polarity for every pair.
       Store all selectors explicitly, including the singleton if present. */
    memset(w.p,(p[0]&1)?255:0,s);if(pairs&7)w.p[s-1]&=(1U<<(pairs&7))-1;w.p+=s;memcpy(out,&count,4);if(r6)*r6=4+(tokens*6+7)/8;return w.p-out;
}
static size_t pair3_encode(const uint64_t*p,uint8_t*out,size_t cap){return pair3_encode_stats(p,out,cap,NULL);}
typedef struct {const uint8_t *p,*end;uint64_t a;unsigned used;} PairReader;
static inline void pr_fill(PairReader*r){if(r->used>=16)return;if(r->end-r->p>=4){uint32_t v;memcpy(&v,r->p,4);r->a|=(uint64_t)v<<r->used;r->used+=32;r->p+=4;}else while(r->p<r->end){r->a|=(uint64_t)*r->p++<<r->used;r->used+=8;}}
static inline unsigned pr_rice(PairReader*r){unsigned q=0;pr_fill(r);while(!r->a){if(!r->used)return 0;q+=r->used;if(q>=PAIR_BITS/8)return 0;r->used=0;pr_fill(r);}unsigned z=__builtin_ctzll(r->a);q+=z;if(q>=PAIR_BITS/8||z>=r->used)return 0;if(r->used>=z+4){unsigned len=q*8+((r->a>>(z+1))&7)+1;r->a>>=z+4;r->used-=z+4;return len;}r->a>>=z+1;r->used-=z+1;pr_fill(r);if(r->used<3)return 0;unsigned len=q*8+(r->a&7)+1;r->a>>=3;r->used-=3;return len;}
static inline void pair_ones(uint64_t *p,size_t pos,unsigned len){unsigned sh=pos%64;size_t j=pos/64;unsigned first=64-sh;if(len<first){p[j]|=((UINT64_C(1)<<len)-1)<<sh;return;}p[j++]|=UINT64_MAX<<sh;len-=first;while(len>=64){p[j++]=UINT64_MAX;len-=64;}if(len)p[j]|=(UINT64_C(1)<<len)-1;}
static int pair3_decode(const uint8_t*in,size_t n,uint64_t*out){
    uint32_t count;if(n<6)return 0;memcpy(&count,in,4);if(!count||count>PAIR_BITS)return 0;
    size_t pairs=(count+1)/2,s=(pairs+7)/8;if(n<5+s)return 0;const uint8_t*sel=in+n-s;if((pairs&7)&&(sel[s-1]>>(pairs&7)))return 0;
    PairReader r={in+4,sel,0,0};size_t pos=0;unsigned last=0;if(out)memset(out,0,BLK);
    for(uint32_t i=0;i<count;i++){unsigned pol=((sel[i/16]>>((i/2)%8))&1)^(i&1);if(i&&pol==last)return 0;last=pol;unsigned len=pr_rice(&r);if(!len||len>PAIR_BITS-pos)return 0;if(out&&pol)pair_ones(out,pos,len);pos+=len;}
    return pos==PAIR_BITS&&r.p==r.end&&r.used<8&&!r.a;
}
static int pair3_invert(uint8_t*in,size_t n){if(!pair3_decode(in,n,NULL))return 0;uint32_t count;memcpy(&count,in,4);size_t pairs=(count+1)/2,s=(pairs+7)/8;uint8_t*sel=in+n-s;for(size_t i=0;i<pairs/8;i++)sel[i]^=255;if(pairs%8)sel[s-1]^=(1U<<(pairs%8))-1;return 1;}
#endif
