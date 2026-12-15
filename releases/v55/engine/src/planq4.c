/* Exact sizing of G11 and Q4 choices; no materialized payload. */
#define main engine_main
#include "staged54.c"
#undef main
static void sizes(const uint64_t *p,E *a,E *b,unsigned *fa,unsigned *fb){
 size_t start=0,count=0,rice=0,gol=0,tokens=0,k=0;unsigned prev=p[0]&1;
 for(size_t j=0;j<W;j++){uint64_t x=p[j],t=x^((x<<1)|prev);prev=x>>63;k+=x!=0&&x!=UINT64_MAX;
  while(t){size_t pos=j*64+__builtin_ctzll(t),len=pos-start,z=len-1;count++;rice+=4+(z>>3);gol+=4+z/11+(z%11>=5);tokens+=(len+31)>>5;start=pos;t&=t-1;}}
 size_t len=BB-start,z=len-1;count++;rice+=4+(z>>3);gol+=4+z/11+(z%11>=5);tokens+=(len+31)>>5;
 size_t sel=(count+15)/16,n=4+(gol+7)/8+sel,m=4+(gol+7)/8+(count+31)/32,r=4+(tokens*6+7)/8;
 *fa=r<=BLK*47/100&&n<=BLK*47/100&&pad8(n)<pad8(r)&&pad8(r)<16+k*62/8;
 *fb=r<=BLK*47/100&&m<=BLK*47/100&&pad8(m)<pad8(r)&&pad8(r)<16+k*62/8;
 if(*fa){*a=(E){0,0,pad8(n)};SETLEN(*a,n,G11);}else *a=choose(p,0,5);
 if(*fb){*b=(E){0,0,pad8(m)};SETLEN(*b,m,Q4);}else *b=choose(p,0,6);
}
int main(int argc,char **argv){ck(argc==6||argc==7,"plan first groups profile seed workers [check]");uint64_t first=strtoull(argv[1],0,0),n=strtoull(argv[2],0,0),seed=strtoull(argv[4],0,0);int prof=atoi(argv[3]),workers=atoi(argv[5]),check=argc==7;
 ck(n&&first+n<=1000000&&prof>=0&&prof<=5&&workers>=1&&workers<=4,"args");uint64_t (*rows)[4]=calloc(n,sizeof(*rows));ck(rows!=NULL,"rows");magic=MAGICQ4;double t=now();omp_set_dynamic(0);
 #pragma omp parallel num_threads(workers)
 {workspace_open();
 #pragma omp for schedule(static)
 for(size_t g=0;g<n;g++){gen_orig(genbuf,first+g,prof,seed);for(size_t j=0;j<GROUP_N;j++){E a,b;unsigned fa,fb;const uint64_t*p=genbuf+j*W;sizes(p,&a,&b,&fa,&fb);if(check){E x=choose(p,0,5),y=choose(p,0,6);ck(a.cap==x.cap&&a.len_mode==x.len_mode&&b.cap==y.cap&&b.len_mode==y.len_mode,"plan equality");}rows[g][0]+=a.cap;rows[g][1]+=b.cap;rows[g][2]+=fa;rows[g][3]+=fb;}}
 workspace_close();}
 for(size_t g=0;g<n;g++)printf("%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64",%"PRIu64"\n",first+g,rows[g][0],rows[g][1],rows[g][2],rows[g][3]);fprintf(stderr,"PASS first=%"PRIu64" groups=%"PRIu64" profile=%d seed=%"PRIu64" check=%d seconds=%.6f\n",first,n,prof,seed,check,now()-t);free(rows);return 0;}
