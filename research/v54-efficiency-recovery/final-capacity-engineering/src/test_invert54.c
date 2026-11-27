/* Forced codec coverage, independent of adaptive mode selection. */
#define INVERT54_NO_MAIN
#include "invert54.c"
int main(void){workspace_open();uint64_t input[W];uint8_t saved[BLK+16];size_t cases=0;
 for(unsigned mode=0;mode<=Q4;mode++)for(unsigned pattern=0;pattern<4;pattern++){
  for(size_t j=0;j<W;j++)input[j]=pattern==0?0:pattern==1?UINT64_MAX:pattern==2?((j%4)?0:UINT64_MAX):((j%8)?UINT64_MAX:UINT64_C(0x0000ffff0000ffff));
  size_t n=0,cap=0; if(mode==RAW){memcpy(buf,input,BLK);n=BLK;}
  else if(mode==LEGACY)n=encode46(input,buf,lit,signbits);
  else if(mode==RUN6)n=run6_encode(input,buf,BLK+16);
  else if(mode==PAIR3)n=pair3_encode(input,buf,BLK+16);
  else if(mode==G11)n=golomb11_encode(input,buf,BLK+16);
  else if(mode==Q4)n=g11_group_encode(input,buf,BLK+16,NULL,4);
  else{n=compress_z(buf,input);for(size_t j=0;j<W;j++)invwords[j]=~input[j];size_t m=compress_z(candidate,invwords);cap=pad8(n>m?n:m);}
  ck(n&&n<=BLK+16,"forced encode");if(!cap)cap=pad8(n);memset(buf+n,0,cap-n);memcpy(saved,buf,cap);E x={0,0,cap};SETLEN(x,n,mode);x=complement(x);for(size_t j=0;j<W;j++)ck(plain[j]==~input[j],"forced inverse");x=complement(x);ck(!memcmp(plain,input,BLK),"double logical");if(mode!=ZSTD)ck(LEN(x)==n&&!memcmp(buf,saved,cap),"double physical");cases++;
 }printf("%zu forced codec cases, all seven modes, double complement PASS\n",cases);
 workspace_close();return 0;}
