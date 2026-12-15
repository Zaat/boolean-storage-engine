/* Native bounded sparse journal span parser. SHA-256 and metadata remain
 * validated by Python; no filesystem writes or cursor publication here. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define MAX_IMAGE (4u<<20)
#define MAX_SPANS 65536u
static uint32_t le32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int replay55_spans(const unsigned char *raw,size_t raw_n,size_t pos,size_t end,
                  const unsigned char *cur,size_t n,unsigned count,
                  unsigned char *before,unsigned char *after,size_t *next){
 if(!raw||!cur||!before||!after||!next||!n||n>MAX_IMAGE||count>MAX_SPANS||count>n||raw_n>(16u<<20)||pos>end||end>raw_n)return 0;
 memcpy(before,cur,n);memcpy(after,cur,n);
 size_t last=0;
 for(unsigned i=0;i<count;i++){
  if(end-pos<8)return 0;
  size_t lo=le32(raw+pos),z=le32(raw+pos+4);pos+=8;
  if(lo<last||lo>n||!z||z>n-lo||z>(end-pos)/2)return 0;
  const unsigned char *b=raw+pos,*a=b+z,*c=cur+lo;
  if(memcmp(c,b,z)&&memcmp(c,a,z))for(size_t j=0;j<z;j++)if(c[j]!=b[j]&&c[j]!=a[j])return 0;
  memcpy(before+lo,b,z);memcpy(after+lo,a,z);pos+=2*z;last=lo+z;
 }
 *next=pos;return 1;
}
