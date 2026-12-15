/* Fixed 6-bit tokens: explicit polarity, and run length 1..32. All
 * bits are represented by stored tokens; no derived generator values.
 * Format: uint32 count followed by LSB-first packed tokens. */
static size_t run6_encode(const uint64_t *p, uint8_t *out, size_t cap) {
    if(cap<5)return 0;
    size_t pos=0,n=4;uint32_t count=0,acc=0;unsigned used=0;
    while(pos<BB){
        size_t j=pos/64;unsigned sh=pos%64;
        uint64_t x=p[j]>>sh;
        if(sh>32 && j+1<W)x|=p[j+1]<<(64-sh);
        unsigned pol=x&1;
        uint64_t diff=(pol?~x:x)|(UINT64_C(1)<<32);
        unsigned run=__builtin_ctzll(diff);
        if(run>BB-pos)run=BB-pos;
        acc|=((pol<<5)|(run-1))<<used;used+=6;
        if(used>=8){if(n>=cap)return 0;out[n++]=(uint8_t)acc;acc>>=8;used-=8;}
        pos+=run;count++;
    }
    if(used){if(n>=cap)return 0;out[n++]=(uint8_t)acc;}
    memcpy(out,&count,4);return n;
}
static int run6_valid(const uint8_t *in,size_t n,uint32_t *count){
    if(n<5)return 0;
    memcpy(count,in,4);
    if(!*count||*count>BB||n!=4+((size_t)*count*6+7)/8)return 0;
    unsigned tail=(*count*6)%8;
    return !tail || !(in[n-1]>>tail);
}
static int run6_decode(const uint8_t *in,size_t n,uint64_t *out){
    uint32_t count;if(!run6_valid(in,n,&count))return 0;
    memset(out,0,BLK);size_t pos=0,at=4;uint32_t acc=0;unsigned used=0;
    for(uint32_t i=0;i<count;i++){
        if(used<6){if(at>=n)return 0;acc|=(uint32_t)in[at++]<<used;used+=8;}
        unsigned token=acc&63;acc>>=6;used-=6;unsigned run=(token&31)+1;
        if(run>BB-pos)return 0;
        if(token&32){size_t j=pos/64;unsigned sh=pos%64;uint64_t mask=(UINT64_C(1)<<run)-1;out[j]|=mask<<sh;if(sh+run>64)out[j+1]|=mask>>(64-sh);}
        pos+=run;
    }
    return pos==BB;
}
static int run6_invert(uint8_t *in,size_t n){
    uint32_t count;if(!run6_valid(in,n,&count))return 0;
    /* Complement every explicit stored run polarity, not an orientation flag.
     * Four tokens use three bytes: polarity bits at 5, 11, 17, 23. */
    size_t groups=count/4;uint8_t *p=in+4;
    for(size_t i=0;i<groups;i++,p+=3){p[0]^=0x20;p[1]^=0x08;p[2]^=0x82;}
    for(unsigned i=0;i<count%4;i++){unsigned bit=6*i+5;p[bit/8]^=1U<<(bit%8);}
    return 1;
}
