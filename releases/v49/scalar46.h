/* Scalar reference of V45 codec format.  No new encoding modes. */
#ifndef BLOCK_SHIFT
#define BLOCK_SHIFT 19
#endif
#define BLK (1UL<<BLOCK_SHIFT)
#define W (BLK/8)
#define MASK (W/8)
#define H62 ((1ULL<<62)-1)
static inline uint64_t ld64(const void*p){uint64_t x;memcpy(&x,p,8);return x;}
static inline void st64(void*p,uint64_t x){memcpy(p,&x,8);}
static inline size_t pad8(size_t n){return (n+7)&~7UL;}
static size_t encode46(const uint64_t*p,uint8_t*out,uint64_t*lit,uint8_t*sign){
 uint32_t*h=(uint32_t*)out;uint8_t*m=out+16;size_t k=0,u=0;unsigned present=0;
 memset(m,0,MASK);memset(sign,0,MASK+64);
 for(size_t j=0;j<W;j++){uint64_t x=p[j];if(x==0||x==UINT64_MAX){if(x)sign[u/8]|=1U<<(u%8);u++;}else{m[j/8]|=1U<<(j%8);lit[k++]=x;present|=1U<<(x&3);}}
 size_t sb=(u+7)/8,off=pad8(16+MASK+sb),n=off+8*k;
 if(!k){int same=1;for(size_t j=1;j<W;j++)if(p[j]!=p[0]){same=0;break;}if(same){h[0]=2;h[1]=p[0]!=0;h[2]=h[3]=0;return 16;}}
 if(n>=BLK+16){h[0]=0;h[1]=h[2]=h[3]=0;memcpy(out+16,p,BLK);return BLK+16;}
 size_t off3=pad8(16+2*MASK+sb),n3=off3+(k/4)*31+(k%4)*8;
 if(k&&present!=15&&n3<n){unsigned miss=__builtin_ctz((~present)&15);memset(m,0,2*MASK);for(size_t j=0;j<W;j++){uint64_t x=p[j];if(x==0||x==UINT64_MAX)continue;unsigned z=x&3,c=z<miss?z+1:z;m[j/4]|=c<<(2*(j%4));}h[0]=3;h[1]=k;h[2]=sb;h[3]=miss;memcpy(m+2*MASK,sign,sb);memset(out+16+2*MASK+sb,0,off3-16-2*MASK-sb);
 uint8_t*d=out+off3;size_t j=0;for(;j+4<=k;j+=4,d+=31){uint64_t a=lit[j]>>2,b=lit[j+1]>>2,c=lit[j+2]>>2,e=lit[j+3]>>2;st64(d,a|(b<<62));st64(d+8,(b>>2)|(c<<60));st64(d+16,(c>>4)|(e<<58));uint64_t t=e>>6;memcpy(d+24,&t,7);}for(;j<k;j++,d+=8)st64(d,lit[j]>>2);return n3;}
 h[0]=1;h[1]=k;h[2]=sb;h[3]=0;memcpy(m+MASK,sign,sb);memset(out+16+MASK+sb,0,off-16-MASK-sb);memcpy(out+off,lit,k*8);return n;
}
static void decode46(const uint8_t*p,uint64_t*out){uint32_t h[4];memcpy(h,p,16);if(h[0]==0){memcpy(out,p+16,BLK);return;}if(h[0]==2){memset(out,h[1]?255:0,BLK);return;}
 const uint8_t*m=p+16,*s=m+(h[0]==3?2*MASK:MASK),*d=p+pad8(16+(h[0]==3?2*MASK:MASK)+h[2]);size_t k=0,u=0;
 for(size_t j=0;j<W;j++){unsigned c=h[0]==3?(m[j/4]>>(2*(j%4)))&3:(m[j/8]>>(j%8))&1;if(!c){out[j]=(s[u/8]>>(u%8)&1)?UINT64_MAX:0;u++;continue;}if(h[0]==1){out[j]=ld64(d+8*k++);continue;}size_t g=k/4,r=k%4;uint64_t hi;if(g>=h[1]/4)hi=ld64(d+g*31+r*8);else{size_t bit=r*62,off=bit/8;unsigned sh=bit%8;size_t ct=(62+sh+7)/8;uint64_t a=0;memcpy(&a,d+g*31+off,ct>8?8:ct);hi=a>>sh;if(ct>8)hi|=(uint64_t)d[g*31+off+8]<<(64-sh);}out[j]=(hi<<2)|(c<=h[3]?c-1:c);k++;}
}
/* Physical inverse, preserves all encoded lengths. */
static size_t invert46(uint8_t*p){uint32_t*h=(uint32_t*)p;if(h[0]==2){h[1]^=1;return 16;}if(h[0]==0){for(size_t j=0;j<W;j++)st64(p+16+8*j,~ld64(p+16+8*j));return BLK+16;}
 size_t sb=h[2],k=h[1],u=W-k,m=h[0]==3?2*MASK:MASK,off=pad8(16+m+sb);uint8_t*s=p+16+m,*d=p+off;for(size_t j=0;j<sb;j++)s[j]=~s[j];if(u&7)s[sb-1]&=(1U<<(u&7))-1;
 if(h[0]==3){h[3]=3-h[3];for(size_t j=0;j<m;j++)p[16+j]^=(p[16+j]&0x55)<<1;size_t n=k/4*31;for(size_t j=0;j<n;j++)d[j]=~d[j];for(size_t j=0;j<k%4;j++)st64(d+n+8*j,ld64(d+n+8*j)^H62);return off+n+k%4*8;}for(size_t j=0;j<k;j++)st64(d+8*j,~ld64(d+8*j));return off+k*8;}
