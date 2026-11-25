/* V46 generator and helpers, fixed 512 KiB corpus block boundaries. */
#define GEN_BYTES (1UL<<19)
#define GEN_WORDS (GEN_BYTES/8)
static uint64_t mix(uint64_t x){x+=UINT64_C(0x9e3779b97f4a7c15);x=(x^(x>>30))*UINT64_C(0xbf58476d1ce4e5b9);x=(x^(x>>27))*UINT64_C(0x94d049bb133111eb);return x^(x>>31);}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static void ck(int ok,const char*s){if(!ok){fprintf(stderr,"FAIL %s errno=%d\n",s,errno);exit(2);}}
static int cmp(const void*a,const void*b){uint64_t x=*(const uint64_t*)a,y=*(const uint64_t*)b;return(x>y)-(x<y);}
static void io(int fd,void*b,size_t n,uint64_t o,int wr){size_t d=0;while(d<n){ssize_t r=wr?pwrite(fd,(char*)b+d,n-d,o+d):pread(fd,(char*)b+d,n-d,o+d);if(r<0&&errno==EINTR)continue;ck(r>0,"io");d+=r;}}
static uint64_t alloc(int f){struct stat s;ck(!fstat(f,&s),"stat");return(uint64_t)s.st_blocks*512;}
static uint64_t lane(uint64_t seed,uint64_t j,unsigned k){return mix(seed^(j*8+k));}
static uint64_t andlanes(uint64_t seed,uint64_t j,unsigned n){uint64_t x=UINT64_MAX;for(unsigned k=0;k<n;k++)x&=lane(seed,j,k);return x;}
static void gen(uint64_t*p,size_t block,int type,uint64_t seed){uint64_t prev=mix(seed^block^UINT64_C(0xA24BAED4963EE407))&1;for(size_t j=0;j<GEN_WORDS;j++){uint64_t i=block*GEN_WORDS+j,x;if(type<2){x=mix(seed+i);if(type==1&&!(x&3))x=(x&4)?UINT64_MAX:0;}else if(type<5){x=andlanes(seed,i,2*(type-1));x^=x<<1;x^=x<<2;x^=x<<4;x^=x<<8;x^=x<<16;x^=x<<32;if(prev)x=~x;prev=x>>63;}else{unsigned k=mix(seed^(i/512)^UINT64_C(0x9FB21C651E98DF25))%5;x=k==0?andlanes(seed,i,6):k==1?andlanes(seed,i,3):k==2?lane(seed,i,0):k==3?~andlanes(seed,i,3):~andlanes(seed,i,6);}p[j]=x;}}
