#ifndef LEGACY_GUARD_H
#define LEGACY_GUARD_H
/* Validate inherited modes before any header-driven access. No generator. */
static int legacy_valid(const uint8_t *p,size_t n){
 uint32_t h[4];if(n<16)return 0;memcpy(h,p,16);
 if(h[0]==0)return n==BLK+16&&!h[1]&&!h[2]&&!h[3];
 if(h[0]==2)return n==16&&h[1]<=1&&!h[2]&&!h[3];
 if(h[0]!=1&&h[0]!=3)return 0;
 size_t k=h[1],m=h[0]==3?2*MASK:MASK;if(k>W||(h[0]==1?h[3]!=0:h[3]>3))return 0;
 size_t u=W-k,sb=(u+7)/8,off=pad8(16+m+sb);if(h[2]!=sb||n!=off+(h[0]==3?k/4*31+k%4*8:k*8))return 0;
 size_t tagged=0;for(size_t j=0;j<m;j++){unsigned x=p[16+j];tagged+=__builtin_popcount(h[0]==3?(x|(x>>1))&0x55:x);}
 if(tagged!=k)return 0;if((u&7)&&(p[16+m+sb-1]>>(u&7)))return 0;
 return 1;
}
#endif
