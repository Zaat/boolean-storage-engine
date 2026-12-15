/* Native little-endian v1: u32 maximal-run count, Golomb-11 length stream
 * (unary zeroes, one terminator, truncated 3/4-bit remainder; length minus 1),
 * then ceil(ceil(count/2)/8) explicit pair-polarity bits, LSB first.
 * Every pair has its own value selector; an odd last run is a singleton.
 * Decoder bounds all stream reads and requires canonical padding. */
#ifndef GOLOMB11_H
#define GOLOMB11_H
#define G11_BITS (BLK*8UL)
#ifdef G11_LUT
#include "g11_lut.h"
#endif
typedef struct {uint8_t *p,*end; uint64_t a; unsigned used;} G11Writer;
/* Batch bytes in a 64-bit accumulator. n <= 27, used < 32. */
static inline int gw_bits(G11Writer *w,uint64_t x,unsigned n){
    w->a|=x<<w->used; w->used+=n;
    if(w->used>=32){if(w->end-w->p<4)return 0;uint32_t v=(uint32_t)w->a;memcpy(w->p,&v,4);w->p+=4;w->a>>=32;w->used-=32;}return 1;
}
static inline int gw_rice(G11Writer*w,unsigned len){unsigned x=len-1;
#ifdef G11_LUT
    if(x<128){uint32_t code=g11_enc[x];return gw_bits(w,code&65535,code>>16);}
#endif
    unsigned q=x/11,r=x%11,n=3;if(r>=5){r+=5;r=(r>>1)|((r&1)<<3);n=4;}while(q>=24){if(!gw_bits(w,0,24))return 0;q-=24;}return gw_bits(w,(UINT64_C(1)|((uint64_t)r<<1))<<q,q+1+n);}
/* Enumerate transitions once per input word; no dependent word reload per run. */
/* Q4 uses the same length stream, with an explicit selector per four runs. */
static size_t g11_group_encode(const uint64_t*p,uint8_t*out,size_t cap,size_t *r6,unsigned width){
    if(cap<6)return 0;G11Writer w={out+4,out+cap,0,0};size_t start=0;uint32_t count=0;unsigned prev=p[0]&1;size_t tokens=0;
    for(size_t j=0;j<G11_BITS/64;j++){
        uint64_t x=p[j],t=x^((x<<1)|prev);prev=x>>63;
        while(t){size_t pos=j*64+__builtin_ctzll(t);unsigned len=pos-start;if(!gw_rice(&w,len))return 0;tokens+=(len+31)/32;count++;start=pos;t&=t-1;}
    }
    unsigned len=G11_BITS-start;if(!gw_rice(&w,len))return 0;tokens+=(len+31)/32;count++;
    while(w.used){if(w.p==w.end)return 0;*w.p++=(uint8_t)w.a;w.a>>=8;w.used=w.used>=8?w.used-8:0;}
    size_t pairs=(count+width-1)/width,s=(pairs+7)/8;if((size_t)(w.end-w.p)<s)return 0;
    /* Maximal alternating runs have identical first polarity for every pair.
       Store every group selector explicitly, including any partial final group. */
    memset(w.p,(p[0]&1)?255:0,s);if(pairs&7)w.p[s-1]&=(1U<<(pairs&7))-1;w.p+=s;memcpy(out,&count,4);if(r6)*r6=4+(tokens*6+7)/8;return w.p-out;
}
static size_t golomb11_encode_stats(const uint64_t*p,uint8_t*out,size_t cap,size_t*r6){return g11_group_encode(p,out,cap,r6,2);}
static size_t golomb11_encode(const uint64_t*p,uint8_t*out,size_t cap){return golomb11_encode_stats(p,out,cap,NULL); }
typedef struct {const uint8_t *p,*end;uint64_t a;unsigned used;} G11Reader;
static inline void gr_fill(G11Reader*r){if(r->used>=16)return;if(r->end-r->p>=4){uint32_t v;memcpy(&v,r->p,4);r->a|=(uint64_t)v<<r->used;r->used+=32;r->p+=4;}else while(r->p<r->end){r->a|=(uint64_t)*r->p++<<r->used;r->used+=8;}}
/* Decode remainder and unary prefix together when the accumulator has room. */
static inline unsigned gr_rice(G11Reader*r){
    unsigned q=0;gr_fill(r);
#ifdef G11_LUT
    if(r->used>=10){unsigned code=g11_dec[r->a&1023];if(code){unsigned n=code>>8;r->a>>=n;r->used-=n;return code&255;}}
#endif
    if(r->a){unsigned z=__builtin_ctzll(r->a);if(z+5<=r->used){
        uint64_t v=r->a>>(z+1);unsigned rem=v&7,longcode=rem>=5;
        unsigned n=z+4+longcode;
        rem=longcode?2*rem+((v>>3)&1)-5:rem;
        r->a>>=n;r->used-=n;return 11*z+rem+1;
    }}
    while(!r->a){if(!r->used)return 0;q+=r->used;if(q>G11_BITS/11)return 0;r->used=0;gr_fill(r);}
    unsigned z=__builtin_ctzll(r->a);q+=z;if(q>G11_BITS/11||z>=r->used)return 0;r->a>>=z+1;r->used-=z+1;
    if(r->used<4)gr_fill(r);if(r->used<3)return 0;unsigned rem=r->a&7,n=3;
    if(rem>=5){if(r->used<4)return 0;rem=2*rem+((r->a>>3)&1)-5;n=4;}
    r->a>>=n;r->used-=n;return q*11+rem+1;
}
static inline void g11_ones(uint64_t *p,size_t pos,unsigned len){unsigned sh=pos%64;size_t j=pos/64;unsigned first=64-sh;if(len<first){p[j]|=((UINT64_C(1)<<len)-1)<<sh;return;}p[j++]|=UINT64_MAX<<sh;len-=first;while(len>=64){p[j++]=UINT64_MAX;len-=64;}if(len)p[j]|=(UINT64_C(1)<<len)-1;}
static int g11_group_decode(const uint8_t*in,size_t n,uint64_t*out,unsigned width){
    uint32_t count;if(n<6)return 0;memcpy(&count,in,4);if(!count||count>G11_BITS)return 0;
    size_t pairs=(count+width-1)/width,s=(pairs+7)/8;if(n<5+s)return 0;const uint8_t*sel=in+n-s;if((pairs&7)&&(sel[s-1]>>(pairs&7)))return 0;
    /* Canonical maximal runs alternate; every stored pair selector must
       equal the first. Check every physical selector before decoding. */
    unsigned pol=sel[0]&1,fill=pol?255:0;
    for(size_t j=0;j<pairs/8;j++)if(sel[j]!=fill)return 0;
    if(pairs&7){unsigned mask=(1U<<(pairs&7))-1;if(sel[s-1]!=(fill&mask))return 0;}
    G11Reader r={in+4,sel,0,0};size_t pos=0;
    if(out){
        memset(out,0,BLK);
        uint32_t i=0;
        for(;i+1<count;i+=2){
            unsigned a=gr_rice(&r),b=gr_rice(&r);
            if(!a||!b||a>G11_BITS-pos||b>G11_BITS-pos-a)return 0;
            if(pol)g11_ones(out,pos,a);else g11_ones(out,pos+a,b);
            pos+=a+b;
        }
        if(i<count){unsigned len=gr_rice(&r);if(!len||len>G11_BITS-pos)return 0;if(pol)g11_ones(out,pos,len);pos+=len;}
    }else{
        for(uint32_t i=0;i<count;i++){unsigned len=gr_rice(&r);if(!len||len>G11_BITS-pos)return 0;pos+=len;}
    }
    return pos==G11_BITS&&r.p==r.end&&r.used<8&&!r.a;
}
static int g11_group_invert(uint8_t*in,size_t n,unsigned width){if(!g11_group_decode(in,n,NULL,width))return 0;uint32_t count;memcpy(&count,in,4);size_t pairs=(count+width-1)/width,s=(pairs+7)/8;uint8_t*sel=in+n-s;for(size_t i=0;i<pairs/8;i++)sel[i]^=255;if(pairs%8)sel[s-1]^=(1U<<(pairs%8))-1;return 1;}
static int golomb11_decode(const uint8_t*in,size_t n,uint64_t*out){return g11_group_decode(in,n,out,2);}
static int golomb11_invert(uint8_t*in,size_t n){return g11_group_invert(in,n,2);}
static int q4_decode(const uint8_t*in,size_t n,uint64_t*out){return g11_group_decode(in,n,out,4);}
static int q4_invert(uint8_t*in,size_t n){return g11_group_invert(in,n,4);}
#endif
