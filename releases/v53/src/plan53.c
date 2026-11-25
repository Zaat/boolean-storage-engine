/* Exact size planner: same frozen generator and selection proof as engine.
 * No stored payload, no capacity claim. --check compares all planned extents
 * to actual choose() output in this bounded segment. */
#define main engine_main
#include "staged53.c"
#undef main
static E size_only(const uint64_t*p,int *fast){
 size_t start=0,count=0,q8=0,tokens=0;unsigned prev=p[0]&1;size_t k=0;
 for(size_t j=0;j<W;j++){uint64_t x=p[j],t=x^((x<<1)|prev);prev=x>>63;k+=x!=0&&x!=UINT64_MAX;
  while(t){size_t pos=j*64+__builtin_ctzll(t),len=pos-start;count++;q8+=(len-1)>>3;tokens+=(len+31)>>5;start=pos;t&=t-1;}}
 size_t len=BB-start;count++;q8+=(len-1)>>3;tokens+=(len+31)>>5;
 size_t n=4+(4*count+q8+7)/8+((count+1)/2+7)/8,r=4+(tokens*6+7)/8;
 if(r<=BLK*47/100&&pad8(n)<pad8(r)&&pad8(r)<16+k*62/8){E x={0,0,pad8(n)};SETLEN(x,n,PAIR3);*fast=1;return x;}
 *fast=0;return choose(p,0,3);
}
int main(int argc,char**argv){ck(argc==6||argc==7,"plan first groups profile seed workers [check]");uint64_t first=strtoull(argv[1],0,0),n=strtoull(argv[2],0,0),seed=strtoull(argv[4],0,0);int prof=atoi(argv[3]),workers=atoi(argv[5]),check=argc==7;
 ck(n&&first+n<=1000000&&prof>=0&&prof<=5&&workers>=1&&workers<=4,"args");uint64_t *caps=calloc(n,sizeof(*caps)),*fasts=calloc(n,sizeof(*fasts));ck(caps&&fasts,"result arrays");magic=MAGIC53;double t=now();omp_set_dynamic(0);
 #pragma omp parallel num_threads(workers)
 {workspace_open();
 #pragma omp for schedule(static)
 for(size_t g=0;g<n;g++){gen_orig(genbuf,first+g,prof,seed);uint64_t sum=0,fastn=0;for(size_t b=0;b<GROUP_N;b++){int fast;const uint64_t*p=genbuf+b*W;E x=size_only(p,&fast);if(check){E y=choose(p,0,3);ck(x.cap==y.cap&&x.len_mode==y.len_mode,"planner equality");}sum+=x.cap;fastn+=fast;}caps[g]=sum;fasts[g]=fastn;}
 workspace_close();}
 for(size_t g=0;g<n;g++)printf("%"PRIu64",%"PRIu64",%"PRIu64"\n",first+g,caps[g],fasts[g]);fprintf(stderr,"PASS first=%"PRIu64" groups=%"PRIu64" workers=%d check=%d seconds=%.6f\n",first,n,workers,check,now()-t);free(caps);free(fasts);return 0;}
