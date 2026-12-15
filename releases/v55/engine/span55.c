/* Same canonical spans as V54: join runs separated by <=4 equal bytes. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#if defined(__AVX2__)
#include <immintrin.h>
#endif
int span55(const unsigned char *b,const unsigned char *a,size_t n,uint32_t *out,size_t cap){
 if(!a||!b||!out||!n||n>(4u<<20)||!cap||cap>65536)return -2;
 size_t k=0,i=0;
 while(i<n){
#if defined(__AVX2__)
  while(n-i>=32){__m256i x=_mm256_loadu_si256((const __m256i*)(b+i)),y=_mm256_loadu_si256((const __m256i*)(a+i));uint32_t d=~(uint32_t)_mm256_movemask_epi8(_mm256_cmpeq_epi8(x,y));if(d){i+=__builtin_ctz(d);break;}i+=32;}
#endif
  while(i<n&&b[i]==a[i])i++;
  if(i==n)break;
  size_t lo=i;
#if defined(__AVX2__)
  while(n-i>=32){__m256i x=_mm256_loadu_si256((const __m256i*)(b+i)),y=_mm256_loadu_si256((const __m256i*)(a+i));uint32_t eq=(uint32_t)_mm256_movemask_epi8(_mm256_cmpeq_epi8(x,y));if(eq){i+=__builtin_ctz(eq);break;}i+=32;}
#endif
  while(i<n&&b[i]!=a[i])i++;
  if(k&&lo-out[2*k-1]<=4)out[2*k-1]=(uint32_t)i;
  else{if(k==cap)return -1;out[2*k]=(uint32_t)lo;out[2*k+1]=(uint32_t)i;k++;}
 }
 return (int)k;
}
