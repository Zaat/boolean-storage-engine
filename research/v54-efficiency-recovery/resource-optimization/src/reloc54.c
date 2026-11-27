/* V54 experimental relocation worker. Base immutable; no generator reads. */
#define main benchmark_main
#include "staged54.c"
#undef main
#include "resident_index54.h"
static void hexout(const uint8_t *p,size_t n){for(size_t j=0;j<n;j++)printf("%02x",p[j]);puts("");fflush(stdout);}
static void hexin(uint8_t *p,size_t n){for(size_t j=0;j<n;j++){unsigned a;ck(scanf("%2x",&a)==1,"hex input");p[j]=(uint8_t)a;}}
int main(int argc,char **argv){
 ck(argc==2,"base fd");int f=atoi(argv[1]);Header h;io(f,&h,sizeof h,0,0);
 ck((h.magic==MAGIC53||h.magic==MAGIC54)&&h.block_bytes==BLK&&h.bits&&h.bits%(GEN_BYTES*8UL)==0&&h.bits/(GEN_BYTES*8UL)<=8000&&h.count==h.bits/BB,"header");
 magic=h.magic;corpus_blocks=h.bits/(GEN_BYTES*8UL);workspace_open();resident_open(f);
 printf("READY %"PRIu64"\n",h.bits);fflush(stdout);
 char op;size_t i,n;unsigned mode;
 while(scanf(" %c",&op)==1){
  if(op=='B'){ck(scanf("%zu",&i)==1&&i<NB,"base frame");E x=resident_get(i);io(f,buf,LEN(x),x.off,0);memset(buf+LEN(x),0,64);decode_block(x,buf,plain);hexout((uint8_t*)plain,BLK);}
  else if(op=='D'){ck(scanf("%u %zu",&mode,&n)==2&&mode<=(magic==MAGIC53?PAIR3:G11)&&n>0&&n<=BLK,"decode extent");hexin(buf,n);memset(buf+n,0,64);E x={0,0,pad8(n)};SETLEN(x,n,mode);if(mode==RAW)ck(n==BLK,"raw len");decode_block(x,buf,plain);hexout((uint8_t*)plain,BLK);}
  else if(op=='E'){ck(scanf("%u",&mode)==1&&(mode==3||mode==4||mode==5)&&!(mode!=3&&magic==MAGIC53),"encode mode");hexin((uint8_t*)expected,BLK);E x=choose(expected,0,mode);ck(x.cap<=BLK,"slot cap");printf("%u %u ",MODE(x),LEN(x));hexout(buf,LEN(x));}
  else ck(0,"command");
 }
 ck(feof(stdin)&&!ferror(stdin),"input");resident_close();workspace_close();return 0;
}
