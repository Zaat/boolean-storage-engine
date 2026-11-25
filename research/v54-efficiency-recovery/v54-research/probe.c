/* V54 isolated codec/index experiment. Frozen V53 generator, B2b only.
 * No full-store claim; tests materialize one microblock at a time. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <assert.h>
#include <inttypes.h>
#define B 4096u
#define N (B*8u)
#define G (1u<<19)
static uint64_t mix(uint64_t x){x+=UINT64_C(0x9e3779b97f4a7c15);x=(x^(x>>30))*UINT64_C(0xbf58476d1ce4e5b9);x=(x^(x>>27))*UINT64_C(0x94d049bb133111eb);return x^(x>>31);}
static void gen(uint64_t*p,size_t block,uint64_t seed){uint64_t prev=mix(seed^block^UINT64_C(0xA24BAED4963EE407))&1;for(size_t j=0;j<G/8;j++){uint64_t i=block*(G/8)+j,x=UINT64_MAX;for(unsigned k=0;k<4;k++)x&=mix(seed^(i*8+k));x^=x<<1;x^=x<<2;x^=x<<4;x^=x<<8;x^=x<<16;x^=x<<32;if(prev)x=~x;prev=x>>63;p[j]=x;}}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
typedef struct{uint8_t *p;size_t pos,lim;} BW;
static int put(BW*w,unsigned x,unsigned n){if(n>w->lim-w->pos)return 0;while(n--){if(x&1)w->p[w->pos/8]|=1u<<(w->pos%8);w->pos++;x>>=1;}return 1;}
static int get(BW*w,unsigned n,unsigned*out){if(n>w->lim-w->pos)return 0;*out=0;for(unsigned k=0;k<n;k++,w->pos++)*out|=((w->p[w->pos/8]>>(w->pos%8))&1u)<<k;return 1;}
static int runput(BW*w,unsigned l,unsigned m){unsigned x=l-1,q=x/m,r=x%m;while(q--)if(!put(w,0,1))return 0;if(!put(w,1,1))return 0;if(m==8)return put(w,r,3);if(r<5)return put(w,r,3);r+=5;return put(w,r>>1,3)&&put(w,r&1,1);}
static unsigned runget(BW*w,unsigned m){unsigned q=0,v,r;do{if(!get(w,1,&v))return 0;if(!v&&++q>=N/m+1)return 0;}while(!v);if(!get(w,3,&r))return 0;if(m==11&&r>=5){if(!get(w,1,&v))return 0;r=2*r+v-5;}return q*m+r+1;}
static size_t encode(const uint64_t*p,uint8_t*out,unsigned m){memset(out,0,B+32);BW w={out+4,0,(B+28)*8};size_t start=0;uint32_t count=0;unsigned prev=p[0]&1;for(size_t j=0;j<B/8;j++){uint64_t x=p[j],t=x^((x<<1)|prev);prev=x>>63;while(t){size_t pos=j*64+__builtin_ctzll(t);if(!runput(&w,pos-start,m))return 0;count++;start=pos;t&=t-1;}}if(!runput(&w,N-start,m))return 0;count++;size_t pos=4+(w.pos+7)/8,pairs=(count+1)/2,s=(pairs+7)/8;if(pos+s>B+32)return 0;memset(out+pos,(p[0]&1)?255:0,s);if(pairs&7)out[pos+s-1]&=(1u<<(pairs&7))-1;memcpy(out,&count,4);return pos+s;}
static void ones(uint64_t*p,size_t pos,unsigned l){while(l){unsigned sh=pos%64,k=64-sh;if(k>l)k=l;uint64_t v=k==64?UINT64_MAX:((UINT64_C(1)<<k)-1);p[pos/64]|=v<<sh;pos+=k;l-=k;}}
static int decode(uint8_t*in,size_t n,unsigned m,uint64_t*out){uint32_t c;if(n<6)return 0;memcpy(&c,in,4);if(!c||c>N)return 0;size_t pairs=(c+1)/2,s=(pairs+7)/8;if(n<5+s)return 0;uint8_t*sel=in+n-s;if((pairs&7)&&(sel[s-1]>>(pairs&7)))return 0;BW w={in+4,0,(n-s-4)*8};size_t pos=0;unsigned last=0;memset(out,0,B);for(unsigned i=0;i<c;i++){unsigned pol=((sel[i/16]>>((i/2)%8))&1)^(i&1),l=runget(&w,m);if(!l||l>N-pos||(i&&pol==last))return 0;last=pol;if(pol)ones(out,pos,l);pos+=l;}if(pos!=N||w.lim-w.pos>=8)return 0;unsigned tail;return get(&w,w.lim-w.pos,&tail)&&tail==0;}
static void invert(uint8_t*p,size_t n){uint32_t c;memcpy(&c,p,4);size_t pairs=(c+1)/2,s=(pairs+7)/8;uint8_t*sel=p+n-s;for(size_t j=0;j<pairs/8;j++)sel[j]^=255;if(pairs%8)sel[s-1]^=(1u<<(pairs%8))-1;}
/* 32-bit shard-relative offset; 13-bit length; 10-bit aligned capacity;
 * 3-bit mode; six reserved bits checked. */
typedef struct{uint32_t off,meta;} E8;
_Static_assert(sizeof(E8)==8,"extent width");
static int pack(uint64_t off,unsigned len,unsigned cap,unsigned mode,E8*out){if(off>UINT32_MAX||!len||len>4112||cap<len||cap>4112||(cap&7)||mode>4||off+cap>UINT64_C(4294967296))return 0;out->off=off;out->meta=len|((cap/8)<<13)|(mode<<23);return 1;}
static int unpack(E8 x,uint32_t*off,unsigned*len,unsigned*cap,unsigned*mode){if(x.meta>>26)return 0;*off=x.off;*len=x.meta&8191;*cap=((x.meta>>13)&1023)*8;*mode=(x.meta>>23)&7;E8 y;return pack(*off,*len,*cap,*mode,&y)&&y.meta==x.meta;}
static void index_tests(void){E8 x;uint32_t o;unsigned l,c,m;for(unsigned len=1;len<=4112;len++)for(unsigned mode=0;mode<=4;mode++){unsigned cap=(len+7)&~7u;assert(pack(32,len,cap,mode,&x));assert(unpack(x,&o,&l,&c,&m)&&o==32&&l==len&&c==cap&&m==mode);}assert(pack(UINT32_MAX-7,8,8,4,&x));assert(!pack(UINT32_MAX-7,8,16,4,&x));assert(!pack(UINT64_C(1)<<32,8,8,4,&x));assert(!pack(0,0,8,4,&x));assert(!pack(0,8,9,4,&x));assert(!pack(0,8,8,5,&x));assert(pack(0,8,8,4,&x));x.meta|=1u<<31;assert(!unpack(x,&o,&l,&c,&m));}
int main(int argc,char**argv){unsigned groups=argc>1?atoi(argv[1]):64;uint64_t *g=malloc(G),d[B/8];uint8_t buf[B+32],check[B+32];assert(g);index_tests();puts("index: 20560 round trips, 6 rejection checks PASS");uint64_t seeds[]={0,UINT64_C(0xD1B54A32D192ED03)};for(unsigned s=0;s<2;s++){uint64_t bytes[2]={0},raw[2]={0},blocks=0;double enc[2]={0},dec[2]={0};for(unsigned k=0;k<groups;k++){gen(g,k,seeds[s]);for(unsigned j=0;j<G/B;j++){uint64_t *p=g+j*(B/8);for(unsigned h=0;h<2;h++){unsigned z=h^s,m=z?11:8;double t=now();size_t n=encode(p,buf,m);enc[z]+=now()-t;assert(n);raw[z]+=n;bytes[z]+=(n+7)&~7u;memcpy(check,buf,n);t=now();assert(decode(buf,n,m,d)&&!memcmp(p,d,B));invert(buf,n);assert(decode(buf,n,m,d));for(unsigned w=0;w<B/8;w++)assert(d[w]==~p[w]);invert(buf,n);assert(!memcmp(buf,check,n));dec[z]+=now()-t;}blocks++;}}printf("seed=%016"PRIx64" blocks=%"PRIu64" bits=%"PRIu64" rice_len=%"PRIu64" golomb_len=%"PRIu64" rice_padded=%"PRIu64" golomb_padded=%"PRIu64" base16=%"PRIu64" candidate8=%"PRIu64" rice_encode_s=%.6f golomb_encode_s=%.6f rice_check_s=%.6f golomb_check_s=%.6f PASS\n",seeds[s],blocks,blocks*N,raw[0],raw[1],bytes[0],bytes[1],bytes[0]+blocks*16,bytes[1]+blocks*8,enc[0],enc[1],dec[0],dec[1]);}free(g);return 0;}
