#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <errno.h>
#include <inttypes.h>
#define W 65536UL
#define B (W*8)
#define M (W/8)
#define BB (W*64ULL)
#define H62 ((1ULL<<62)-1)
#define MAGIC UINT64_C(0x3733383637534542)
#define RESERVE (15ULL<<30)
typedef struct{uint64_t off,n;} E;
typedef struct{uint64_t magic,blocks;} Head;
static void req(int ok,const char*s){if(!ok){fprintf(stderr,"FAIL %s errno=%d\n",s,errno);exit(2);}}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static uint64_t mix(uint64_t x){x+=UINT64_C(0x9e3779b97f4a7c15);x=(x^(x>>30))*UINT64_C(0xbf58476d1ce4e5b9);x=(x^(x>>27))*UINT64_C(0x94d049bb133111eb);return x^(x>>31);}
static uint64_t orig(uint64_t i){uint64_t x=mix(i);return (x&3)?x:((x&4)?UINT64_MAX:0);}
static void st(void*p,uint64_t x){memcpy(p,&x,8);}
static uint64_t ld(const void*p){uint64_t x;memcpy(&x,p,8);return x;}
static void pack(uint8_t*d,const uint64_t*p){uint64_t a=p[0]>>2,b=p[1]>>2,c=p[2]>>2,e=p[3]>>2;st(d,a|(b<<62));st(d+8,(b>>2)|(c<<60));st(d+16,(c>>4)|(e<<58));uint64_t t=e>>6;memcpy(d+24,&t,7);}
static void unpack(const uint8_t*d,uint64_t*p){uint64_t a=ld(d),b=ld(d+8),c=ld(d+16),e=0;memcpy(&e,d+24,7);p[0]=a<<2;p[1]=((a>>62)|(b<<2))<<2;p[2]=((b>>60)|(c<<4))<<2;p[3]=((c>>58)|(e<<6))<<2;}
static size_t encode(const uint64_t*p,uint8_t*out,uint64_t*lit,uint8_t*sign){
 uint32_t*h=(uint32_t*)out;uint8_t*tag=out+16;size_t k=0,u=0;unsigned present=0;memset(sign,0,M);memset(tag,0,2*M);
 for(size_t j=0;j<W;j++){uint64_t x=p[j];if(x==0||x==UINT64_MAX){sign[u/8]|=(x!=0)<<(u%8);u++;}else{lit[k++]=x;present|=1U<<(x&3);tag[j/8]|=1U<<(j%8);}}
 size_t sb=(u+7)/8,off=(16+M+sb+7)&~7UL,n=off+8*k;
 if(!k&&(p[0]==0||p[0]==UINT64_MAX)){size_t j=1;while(j<W&&p[j]==p[0])j++;if(j==W){h[0]=2;h[1]=p[0]!=0;h[2]=h[3]=0;return 16;}}
 if(n>=B+16){h[0]=h[1]=h[2]=h[3]=0;memcpy(out+16,p,B);return B+16;}
 size_t off3=(16+2*M+sb+7)&~7UL,n3=off3+(k/4)*31+(k%4)*8;
 if(k&&present!=15&&n3<n){unsigned missing=__builtin_ctz((~present)&15);memset(tag,0,2*M);for(size_t j=0;j<W;j++){uint64_t x=p[j];if(x!=0&&x!=UINT64_MAX){unsigned z=x&3,c=z<missing?z+1:z;tag[j/4]|=c<<(2*(j%4));}}h[0]=3;h[1]=(uint32_t)k;h[2]=(uint32_t)sb;h[3]=missing;memcpy(out+16+2*M,sign,sb);memset(out+16+2*M+sb,0,off3-16-2*M-sb);uint8_t*d=out+off3;size_t j=0;for(;j+4<=k;j+=4,d+=31)pack(d,lit+j);for(;j<k;j++,d+=8)st(d,lit[j]>>2);return n3;}
 h[0]=1;h[1]=(uint32_t)k;h[2]=(uint32_t)sb;h[3]=0;memcpy(out+16+M,sign,sb);memset(out+16+M+sb,0,off-16-M-sb);memcpy(out+off,lit,k*8);return n;
}
static void decode(const uint8_t*in,uint64_t*p,uint64_t*lit){
 const uint32_t*h=(const uint32_t*)in;const uint8_t*tag=in+16;if(h[0]==0){memcpy(p,tag,B);return;}if(h[0]==2){memset(p,h[1]?255:0,B);return;}size_t k=0,u=0;const uint8_t*sign=tag+(h[0]==3?2*M:M),*d=in+((16+(h[0]==3?2*M:M)+h[2]+7)&~7UL);
 if(h[0]==3){size_t j=0;for(;j+4<=h[1];j+=4,d+=31)unpack(d,lit+j);for(;j<h[1];j++,d+=8)lit[j]=ld(d)<<2;for(j=0;j<W;j++){unsigned c=(tag[j/4]>>(2*(j%4)))&3;if(c){p[j]=lit[k++]|(c<=h[3]?c-1:c);}else{p[j]=((sign[u/8]>>(u%8))&1)?UINT64_MAX:0;u++;}}}
 else{req(h[0]==1,"mode");for(size_t j=0;j<W;j++){if((tag[j/8]>>(j%8))&1)p[j]=ld(d+8*k++);else{p[j]=((sign[u/8]>>(u%8))&1)?UINT64_MAX:0;u++;}}}
 req(k==h[1],"literal count");
}
static size_t invert(uint8_t*b){uint32_t*h=(uint32_t*)b;if(h[0]==2){h[1]^=1;return 16;}if(!h[0]){for(size_t j=16;j<B+16;j++)b[j]^=255;return B+16;}size_t k=h[1],sb=h[2],m=h[0]==3?2*M:M,off=(16+m+sb+7)&~7UL;uint8_t*tag=b+16,*sign=tag+m,*d=b+off;if(h[0]==3){h[3]=3-h[3];for(size_t j=0;j<m;j++)tag[j]^=(tag[j]&0x55)<<1;}for(size_t j=0;j<sb;j++)sign[j]^=255;if((W-k)&7)sign[sb-1]&=(1U<<((W-k)&7))-1;if(h[0]==3){size_t n=(k/4)*31;for(size_t j=0;j<n;j++)d[j]^=255;for(size_t j=0;j<k%4;j++)st(d+n+8*j,ld(d+n+8*j)^H62);return off+n+(k%4)*8;}for(size_t j=0;j<8*k;j++)d[j]^=255;return off+8*k;}
static void io(int fd,void*b,size_t n,uint64_t o,int wr){size_t done=0;while(done<n){ssize_t r=wr?pwrite(fd,(char*)b+done,n-done,o+done):pread(fd,(char*)b+done,n-done,o+done);if(r<0&&errno==EINTR)continue;req(r>0,"io");done+=r;}}
static uint64_t avail(const char*path){struct statvfs s;req(!statvfs(path,&s),"statvfs");return (uint64_t)s.f_bavail*s.f_frsize;}
static void guard(const char*path){req(avail(path)>=RESERVE,"15 GiB free space guard");}
static int cmp(const void*a,const void*b){uint64_t x=*(const uint64_t*)a,y=*(const uint64_t*)b;return(x>y)-(x<y);}
static void sync_index(int f,E*e,size_t n){Head h={MAGIC,n};io(f,&h,sizeof h,0,1);io(f,e,n*sizeof(E),sizeof h,1);req(!fsync(f),"sync");}
static int reopen(const char*path,int f,E*e,size_t n){req(!close(f),"close");f=open(path,O_RDWR);req(f>=0,"reopen");Head h;io(f,&h,sizeof h,0,0);req(h.magic==MAGIC&&h.blocks==n,"header");io(f,e,n*sizeof(E),sizeof h,0);struct stat stt;req(!fstat(f,&stt),"stat");for(size_t i=0;i<n;i++)req(e[i].off>=sizeof h+n*sizeof(E)&&e[i].n>=16&&e[i].n<=B+16&&e[i].off<=stt.st_size&&e[i].n<=(uint64_t)stt.st_size-e[i].off,"extent bounds");return f;}
int main(int argc,char**argv){req(argc==3,"blocks path");size_t n=strtoull(argv[1],0,10);const char*path=argv[2];uint64_t bits=n*BB;req(n&&n<=89646,"size");uint64_t estimate=(uint64_t)n*403000+RESERVE+(1ULL<<30);req(avail(".")>=estimate,"initial disk headroom");E*e=calloc(n,sizeof(E));uint64_t*p=malloc(B),*lit=malloc(B),*flips=malloc(4000*8);uint8_t*b=malloc(B+128),*sign=malloc(M);req(e&&p&&lit&&flips&&b&&sign,"allocate");int f=open(path,O_CREAT|O_EXCL|O_RDWR,0600);req(f>=0,"fresh file");
#ifdef F_NOCACHE
 req(fcntl(f,F_NOCACHE,1)==0,"F_NOCACHE");
#endif
 uint64_t end=sizeof(Head)+n*sizeof(E);double t=now();for(size_t i=0;i<n;i++){if(!(i%256))guard(".");for(size_t j=0;j<W;j++)p[j]=orig(i*W+j);size_t len=encode(p,b,lit,sign);e[i]=(E){end,len};io(f,b,len,end,1);end+=len;if(i%8192==8191){printf("init_progress blocks=%zu/%zu seconds=%.3f free=%"PRIu64"\n",i+1,n,now()-t,avail("."));fflush(stdout);}}sync_index(f,e,n);printf("init bits=%"PRIu64" bytes=%"PRIu64" sec=%.3f\n",bits,end,now()-t);fflush(stdout);
 size_t m=4000;for(size_t i=0;i<m;i++)flips[i]=mix(i+12354789)%bits;flips[0]=0;flips[1]=bits-1;flips[2]=BB-1;flips[3]=BB;flips[4]=flips[5];qsort(flips,m,8,cmp);size_t k=0;t=now();while(k<m){size_t i=flips[k]/BB;io(f,b,e[i].n,e[i].off,0);decode(b,p,lit);while(k<m&&flips[k]/BB==i){uint64_t bit=flips[k++]%BB;p[bit/64]^=UINT64_C(1)<<(bit%64);}size_t len=encode(p,b,lit,sign);if(len>e[i].n){guard(".");e[i].off=end;end+=len;}e[i].n=len;io(f,b,len,e[i].off,1);}sync_index(f,e,n);printf("point_flips=%zu sec=%.3f file_end=%"PRIu64"\n",m,now()-t,end);fflush(stdout);f=reopen(path,f,e,n);
#ifdef F_NOCACHE
 req(fcntl(f,F_NOCACHE,1)==0,"F_NOCACHE reopen");
#endif
 for(int inv=0;inv<2;inv++){if(inv){t=now();for(size_t i=0;i<n;i++){if(!(i%256))guard(".");io(f,b,e[i].n,e[i].off,0);req(invert(b)==e[i].n,"invert size");io(f,b,e[i].n,e[i].off,1);}req(!fsync(f),"inversion sync");printf("physical_invert bits=%"PRIu64" sec=%.3f\n",bits,now()-t);fflush(stdout);f=reopen(path,f,e,n);
#ifdef F_NOCACHE
 req(fcntl(f,F_NOCACHE,1)==0,"F_NOCACHE reopen");
#endif
 }k=0;uint64_t errors=0;t=now();for(size_t i=0;i<n;i++){if(!(i%256))guard(".");io(f,b,e[i].n,e[i].off,0);decode(b,p,lit);for(size_t j=0;j<W;j++){uint64_t w=i*W+j,x=orig(w);if(inv)x=~x;while(k<m&&flips[k]/64==w)x^=UINT64_C(1)<<(flips[k++]%64);errors+=p[j]!=x;}}printf("verify inv=%d bits=%"PRIu64" errors=%"PRIu64" flips=%zu sec=%.3f\n",inv,bits,errors,k,now()-t);fflush(stdout);req(!errors&&k==m,"full verification");}struct stat stt;req(!fstat(f,&stt),"final stat");printf("PASS bits=%"PRIu64" disk_alloc=%"PRIu64" file_size=%"PRIu64" free=%"PRIu64"\n",bits,(uint64_t)stt.st_blocks*512,(uint64_t)stt.st_size,avail("."));req(!close(f),"final close");free(e);free(p);free(lit);free(flips);free(b);free(sign);return 0;}


[executed on device: Newt.local (15891c21-2c9f-4aea-afa4-a8be4b022cc1)]
