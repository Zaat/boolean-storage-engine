/* Independent arithmetic reference for every legal single run length. */
#define main engine_main
#include "staged54.c"
#undef main
int main(void){
 uint8_t actual[BLK],expected[BLK];
 for(unsigned len=1;len<=G11_BITS;len++){
  memset(actual,0,sizeof actual);memset(expected,0,sizeof expected);
  G11Writer w={actual,actual+sizeof actual,0,0};ck(gw_rice(&w,len),"encode length");
  while(w.used){*w.p++=(uint8_t)w.a;w.a>>=8;w.used=w.used>=8?w.used-8:0;}
  unsigned z=len-1,q=z/11,r=z%11,n=3,pos=q;
  expected[pos/8]|=1u<<(pos%8);pos++;
  if(r>=5){unsigned v=r+5;r=(v>>1)|((v&1)<<3);n=4;}
  for(unsigned i=0;i<n;i++,pos++)if(r&(1u<<i))expected[pos/8]|=1u<<(pos%8);
  size_t bytes=(pos+7)/8;ck((size_t)(w.p-actual)==bytes&&!memcmp(actual,expected,bytes),"exact bitstream");
  G11Reader reader={actual,actual+bytes,0,0};ck(gr_rice(&reader)==len&&reader.p==reader.end&&reader.used<8&&!reader.a,"exact length and padding");
 }
 printf("PASS %lu legal run lengths, exact reference code and decode\n",G11_BITS);return 0;
}
