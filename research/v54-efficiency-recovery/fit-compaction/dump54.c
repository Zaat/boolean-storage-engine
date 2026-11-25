/* Independent full logical snapshot for small-store tests, not an engine API. */
#define main benchmark_main
#include "staged54.c"
#undef main
int main(int argc,char **argv){
 ck(argc==2,"base path");char side[1024];ck(snprintf(side,sizeof side,"%s.pool",argv[1])<(int)sizeof side,"side path");int f=open(argv[1],O_RDONLY),sf=open(side,O_RDONLY);ck(f>=0&&sf>=0,"open");Header h;io(f,&h,sizeof h,0,0);ck((h.magic==MAGIC53||h.magic==MAGIC54)&&h.block_bytes==BLK&&h.bits&&h.bits%(GEN_BYTES*8UL)==0&&h.bits/(GEN_BYTES*8UL)<=8&&h.count==h.bits/BB,"bounded dump header");magic=h.magic;corpus_blocks=h.bits/(GEN_BYTES*8UL);e=calloc(NB,sizeof(E));ck(e!=NULL,"index");workspace_open();load_index(f);pool=(V40Pool){calloc(16000,sizeof(V40Entry)),0,16000};ck(pool.a&&v40_load(sf,&pool,BITS/64),"pool");for(size_t i=0;i<NB;i++){read_block(f,i);decode_block(e[i],buf,plain);v40_apply(&pool,i*W,plain,W);ck(fwrite(plain,1,BLK,stdout)==BLK,"dump");}ck(!fflush(stdout),"stdout");free(e);free(pool.a);workspace_close();close(f);close(sf);return 0;
}
