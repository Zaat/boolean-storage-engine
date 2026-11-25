/* Read-only compaction planner. Reencode one affected frame at a time;
 * never modify the base or drop replacement words here. */
#define main benchmark_main
#include "staged54.c"
#undef main
int main(int argc,char **argv){
 ck(argc==2,"inherited fd");char *end;long f=strtol(argv[1],&end,10);ck(!*end&&f>=0&&f<=INT32_MAX,"fd");
 Header h;io((int)f,&h,sizeof h,0,0);ck((h.magic==MAGIC53||h.magic==MAGIC54)&&h.block_bytes==BLK&&h.bits&&h.bits%(GEN_BYTES*8UL)==0&&h.bits/(GEN_BYTES*8UL)<=8000&&h.count==h.bits/BB,"header");
 magic=h.magic;corpus_blocks=h.bits/(GEN_BYTES*8UL);e=calloc(NB,sizeof(E));ck(e!=NULL,"index");workspace_open();load_index((int)f);
 size_t i,n,last=0;int seen=0;uint64_t w,v;printf("READY %"PRIu64"\n",h.bits);fflush(stdout);
 while(scanf("%zu %zu",&i,&n)==2){
  ck(i<NB&&n>0&&n<=W&&(!seen||i>last),"frame order");seen=1;last=i;
  E old=e[i];read_block((int)f,i);decode_block(old,buf,plain);memcpy(expected,plain,BLK);
  size_t prev=0;for(size_t j=0;j<n;j++){ck(scanf("%"SCNu64" %"SCNx64,&w,&v)==2&&w<W&&(!j||w>prev),"word order");prev=w;expected[w]=v;}
  /* choose() uses plain as scratch, and expected is not overwritten by it. */
  E x=choose(expected,old.off,magic==MAGIC53?3:MODE(old)==G11?5:4);
  if(x.cap>old.cap){puts("SKIP");fflush(stdout);continue;}
  x.cap=old.cap;memset(buf+LEN(x),0,x.cap-LEN(x));decode_block(x,buf,plain);ck(!memcmp(plain,expected,BLK),"compaction roundtrip");
  printf("FIT %"PRIu64" %u %u ",x.off,x.cap,x.len_mode);for(size_t j=0;j<x.cap;j++)printf("%02x",buf[j]);puts("");fflush(stdout);
 }
 ck(feof(stdin)&&!ferror(stdin),"input");free(e);workspace_close();return 0;
}
