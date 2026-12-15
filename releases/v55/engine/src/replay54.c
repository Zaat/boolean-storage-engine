/* Bounded native validation for the existing binary journal. No writes here:
 * Python retains the durable publication and replay ordering. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static uint64_t u64(const unsigned char *p){return (uint64_t)u32(p)|((uint64_t)u32(p+4)<<32);}
int inv54_span_v2(const unsigned char *p,size_t n,unsigned width,uint64_t off,uint64_t length,unsigned maxmode){
 if(!p||!(width==8||width==16)||!n||n%width||n/width>4096||!length||length>(4u<<20)||off>UINT64_MAX-length)return 0;
 uint64_t at=off,end=off+length;
 for(size_t k=0;k<n;k+=width){
  uint64_t pos;uint32_t m,cap,len,mode;
  if(width==8){pos=u32(p+k);m=u32(p+k+4);if(m>>26)return 0;len=m&8191;cap=((m>>13)&1023)*8;mode=(m>>23)&7;}
  else{pos=u64(p+k);m=u32(p+k+8);cap=u32(p+k+12);len=m&0xffffff;mode=m>>24;}
  if(pos!=at||!len||len>cap||cap>4112||cap%8||mode>maxmode||cap>end-at)return 0;
  at+=cap;
 }
 return at==end;
}
int inv54_torn(const unsigned char *actual,const unsigned char *before,const unsigned char *after,size_t n){
 if(!actual||!before||!after||n>(4u<<20))return 0;
 for(size_t i=0;i<n;i++)if(actual[i]!=before[i]&&actual[i]!=after[i])return 0;
 return 1;
}
