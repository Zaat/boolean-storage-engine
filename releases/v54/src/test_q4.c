/* Explicit physical selector coverage: odd/even tails and malformed encodings. */
#define main engine_main
#include "staged54.c"
#undef main
int main(void){
 uint64_t raw[W],out[W];uint8_t a[BLK+16],b[BLK+16],old[BLK+16],bad[BLK+16];
 unsigned cases=0,rejects=0;
 for(unsigned count=1;count<=257;count++)for(unsigned pol=0;pol<2;pol++){
  memset(raw,0,sizeof raw);size_t pos=0;
  for(unsigned i=0;i<count;i++){unsigned len=i+1==count?BB-pos:1+(i*37%53);ck(len>0&&pos+len<=BB,"fixture bounds");if(pol^(i&1))g11_ones(raw,pos,len);pos+=len;}
  size_t n=g11_group_encode(raw,a,sizeof a,NULL,4),m=golomb11_encode(raw,b,sizeof b);size_t qs=(count+3)/4,qb=(qs+7)/8,pb=(count+15)/16;
  ck(n&&m&&n-qb==m-pb&&!memcmp(a,b,n-qb),"identical length stream");
  ck(q4_decode(a,n,out)&&!memcmp(raw,out,BLK),"q4 roundtrip");memcpy(old,a,n);
  ck(q4_invert(a,n)&&!memcmp(old,a,n-qb),"physical unchanged lengths");
  for(size_t j=0;j<qb;j++){unsigned rem=qs%8;unsigned mask=j+1==qb&&rem?(1U<<rem)-1:255;ck((a[n-qb+j]^old[n-qb+j])==mask,"all physical selectors complemented");}
  ck(q4_decode(a,n,out),"inverse decode");for(size_t j=0;j<W;j++)ck(out[j]==~raw[j],"exact complement");
  ck(q4_invert(a,n)&&!memcmp(a,old,n),"byte exact double inversion");
  memcpy(bad,old,n);memset(bad,0,4);ck(!q4_decode(bad,n,out),"zero count rejected");rejects++;
  if(qs>1){memcpy(bad,old,n);bad[n-qb]^=2;ck(!q4_decode(bad,n,out),"inconsistent group selector rejected");rejects++;}
  if(qs%8){memcpy(bad,old,n);bad[n-1]|=1U<<(qs%8);ck(!q4_decode(bad,n,out),"selector padding rejected");rejects++;}
  cases++;
 }
 printf("%u explicit-selector physical complement and roundtrip cases; %u malformed rejections PASS\n",cases,rejects);return 0;
}
