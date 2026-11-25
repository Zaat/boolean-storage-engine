/* Generator-independent, read-only persistent base-word worker. */
#define main benchmark_main
#include "staged54.c"
#undef main
int main(int argc,char **argv){
    ck(argc==2,"session54 inherited fd");
    char *end; long fd=strtol(argv[1],&end,10);
    ck(!*end&&fd>=0&&fd<=INT32_MAX,"fd");
    int f=(int)fd; Header h; io(f,&h,sizeof h,0,0);
    ck((h.magic==MAGIC53||h.magic==MAGIC54)&&h.block_bytes==BLK&&h.bits&&
       h.bits%(GEN_BYTES*8UL)==0&&h.bits/(GEN_BYTES*8UL)<=8000&&h.count==h.bits/BB,"session header");
    magic=h.magic; corpus_blocks=h.bits/(GEN_BYTES*8UL);
    e=calloc(NB,sizeof(E));ck(e!=NULL,"session index");workspace_open();load_index(f);
    printf("READY %"PRIu64"\n",h.bits);fflush(stdout);
    size_t cached=SIZE_MAX;char line[128];
    while(fgets(line,sizeof line,stdin)){
        errno=0;uint64_t word=strtoull(line,&end,10);
        ck(line[0]>='0'&&line[0]<='9'&&!errno&&*end=='\n'&&end[1]==0&&word<h.bits/64,"word address");
        size_t i=word/W;
        if(i!=cached){read_block(f,i);decode_block(e[i],buf,plain);cached=i;}
        printf("%016"PRIx64"\n",plain[word%W]);fflush(stdout);
    }
    ck(!ferror(stdin),"session input");free(e);workspace_close();return 0;
}
