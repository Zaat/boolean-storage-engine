/* Exact capacity accounting for the frozen B2b workload. No payload claim. */
#define main engine_main
#include "staged54.c"
#undef main
static void sizes(const uint64_t *p,uint64_t *row,int check){
 size_t start=0,count=0,gol=0,tokens=0,k=0;unsigned prev=p[0]&1;
 for(size_t j=0;j<W;j++){uint64_t x=p[j],t=x^((x<<1)|prev);prev=x>>63;k+=x!=0&&x!=UINT64_MAX;
  while(t){size_t pos=j*64+__builtin_ctzll(t),len=pos-start,z=len-1;count++;gol+=4+z/11+(z%11>=5);tokens+=(len+31)>>5;start=pos;t&=t-1;}}
 size_t len=BB-start,z=len-1;count++;gol+=4+z/11+(z%11>=5);tokens+=(len+31)>>5;
 size_t r=4+(tokens*6+7)/8;
 unsigned widths[]={4,16,32};
 for(int j=0;j<3;j++){unsigned width=widths[j];size_t n=4+(gol+7)/8+(count+width*8-1)/(width*8);
 int fast=r<=BLK*47/100&&n<=BLK*47/100&&pad8(n)<pad8(r)&&pad8(r)<16+k*62/8;
 size_t cap=pad8(n);if(!fast){E x=choose53(p,0,3);size_t nn=g11_group_encode(p,candidate,x.cap,NULL,width);cap=nn&&pad8(nn)<x.cap?pad8(nn):x.cap;}
 if(check&&(j==0||j==2)){E x=choose(p,0,j==0?6:7);ck(x.cap==cap,"exact chooser equality");}
 row[j]+=cap;row[j+3]+=fast;
 }
}
int main(int argc,char**argv){ck(argc==5||argc==6,"first groups seed workers [check]");uint64_t first=strtoull(argv[1],0,0),n=strtoull(argv[2],0,0),seed=strtoull(argv[3],0,0);int workers=atoi(argv[4]);ck(n&&n<=12000&&first+n<=1000000&&workers>=1&&workers<=4,"bounds");uint64_t (*rows)[6]=calloc(n,sizeof(*rows));ck(rows!=NULL,"rows");magic=MAGICQ32;double t=now();omp_set_dynamic(0);
 #pragma omp parallel num_threads(workers)
 {workspace_open();
 #pragma omp for schedule(static)
 for(size_t g=0;g<n;g++){gen_orig(genbuf,first+g,3,seed);for(size_t j=0;j<GROUP_N;j++)sizes(genbuf+j*W,rows[g],argc==6);}
 workspace_close();}
 for(size_t g=0;g<n;g++)printf("%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64"\n",first+g,rows[g][0],rows[g][1],rows[g][2],rows[g][3],rows[g][4],rows[g][5]);fprintf(stderr,"PASS first=%"PRIu64" groups=%"PRIu64" seed=%"PRIu64" seconds=%.6f\n",first,n,seed,now()-t);free(rows);return 0;}
