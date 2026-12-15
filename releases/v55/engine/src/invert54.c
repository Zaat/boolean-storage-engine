/* Bounded physical inversion planner. Read-only input; binary after-images. */
#define main benchmark_main
#include "staged54.c"
#undef main
#include "resident_index54.h"
#include <sys/vfs.h>
static uint64_t cache_cursor;
static int disk_file(int fd){struct statfs st;return fstatfs(fd,&st)!=0||st.f_type!=0x01021994;}
/* Large file folios can span a chunk boundary. Evict completed, aligned
 * 16 MiB windows instead of individually rounded frame chunks. */
static void cache_through(int f,uint64_t end){
 if(!disk_file(f))return;
 const uint64_t unit=16ULL<<20;uint64_t stop=end&~(unit-1);
 if(stop>cache_cursor){ck(!posix_fadvise(f,cache_cursor,stop-cache_cursor,POSIX_FADV_DONTNEED),"planner cache window");cache_cursor=stop;}
}
static void emit(const void *p,size_t n){ck(fwrite(p,1,n,stdout)==n,"plan output");}
static void get(void *p,size_t n){ck(fread(p,1,n,stdin)==n,"extent input");}
/* Caller has already decoded and validated the entire selector stream.
 * Preserve run lengths and padding; complement every physical pair selector. */
static void complement_validated_pairs(uint8_t *b,size_t n,unsigned width){
 uint32_t count;memcpy(&count,b,4);size_t pairs=(count+width-1)/width,bytes=(pairs+7)/8;
 uint8_t *sel=b+n-bytes;
 for(size_t i=0;i<pairs/8;i++)sel[i]^=255;
 if(pairs%8)sel[bytes-1]^=(1U<<(pairs%8))-1;
}
static E complement(E x){
 decode_block(x,buf,expected);
 unsigned mode=MODE(x),n=LEN(x);
 if(mode==RAW){for(size_t j=0;j<W;j++)st64(buf+8*j,~ld64(buf+8*j));}
 else if(mode==LEGACY){ck(legacy_valid(buf,n),"legacy");ck(invert46(buf)==n,"legacy invert");}
 else if(mode==RUN6)ck(run6_invert(buf,n),"run6 invert");
 else if(mode==PAIR3||mode==G11||mode==Q4||mode==Q32)complement_validated_pairs(buf,n,mode==Q32?32:mode==Q4?4:2);
 else {for(size_t j=0;j<W;j++)invwords[j]=~expected[j];size_t z=compress_z(candidate,invwords);if(z>x.cap){fprintf(stderr,"inverse capacity\n");exit(3);}memcpy(buf,candidate,z);SETLEN(x,z,ZSTD);}
 memset(buf+LEN(x),0,x.cap-LEN(x));decode_block(x,buf,plain);
 for(size_t j=0;j<W;j++)ck(plain[j]==~expected[j],"inverse roundtrip");return x;
}
static void extent(void){uint32_t a[3];get(a,sizeof a);ck(a[0]<=Q32&&a[1]>0&&a[1]<=a[2]&&a[2]<=BLK+16&&a[2]%8==0,"extent geometry");E x={0,0,a[2]};SETLEN(x,a[1],a[0]);if(a[0]==RAW)ck(a[1]==BLK,"raw length");get(buf,a[2]);ck(fgetc(stdin)==EOF,"trailing input");memset(buf+a[2],0,64);x=complement(x);uint32_t n=LEN(x);emit(&n,4);emit(buf,x.cap);}
#ifndef INVERT54_NO_MAIN
static void open_base(int f){Header h;io(f,&h,sizeof h,0,0);ck((h.magic==MAGIC53||compact_magic(h.magic))&&h.block_bytes==BLK&&h.bits&&h.bits%(GEN_BYTES*8UL)==0&&h.bits/(GEN_BYTES*8UL)<=8000&&h.count==h.bits/BB,"header");magic=h.magic;corpus_blocks=h.bits/(GEN_BYTES*8UL);resident_open(f);if(disk_file(f)){ck(!posix_fadvise(f,0,0,POSIX_FADV_RANDOM),"planner cache advisory");release_cache(f,0,index_end(),0);}
 }
static void plan(int f,size_t first,size_t count,int preflight){ck(first<NB&&count&&count<=4096,"chunk range");if(count>NB-first)count=NB-first;
 uint64_t start=resident_get(first).off,end=start;size_t k=0;while(k<count){E x=resident_get(first+k);if(x.off+x.cap-start>4*1024*1024)break;end=x.off+x.cap;k++;}ck(k>0,"chunk size");count=k;
 size_t ni=count*index_width(),nd=end-start;uint8_t *old=malloc(nd),*after=malloc(nd),*ix=malloc(ni),*nx=malloc(ni);ck(old&&after&&ix&&nx,"plan alloc");uint64_t ioff=sizeof(Header)+first*index_width();io(f,old,nd,start,0);io(f,ix,ni,ioff,0);
 const char *env=getenv("BSE_INVERT_WORKERS");char *endp=NULL;long requested=env?strtol(env,&endp,10):2;ck((!env||(endp!=env&&!*endp))&&requested>=1&&requested<=4,"planner worker bound");int workers=(int)requested;
 #pragma omp parallel num_threads(workers)
 {
 if(omp_get_thread_num()!=0)workspace_open();
 #pragma omp for schedule(static)
 for(size_t j=0;j<count;j++){E x; if(compact_magic(magic)){E8 y;memcpy(&y,ix+j*sizeof y,sizeof y);ck(unpack8(y,&x),"current index");}else memcpy(&x,ix+j*sizeof x,sizeof x);E prior=resident_get(first+j);ck(x.off==prior.off&&x.cap==prior.cap&&MODE(x)==MODE(prior)&&LEN(x)>0&&LEN(x)<=x.cap,"index geometry changed");memcpy(buf,old+x.off-start,x.cap);memset(buf+x.cap,0,64);/* All fixed-length codecs have a length-preserving physical complement.
 * Preflight validates the source; ZSTD still needs exact recompression.
 * Execution retains independent full before/after decoding and comparison. */
 if(preflight && MODE(x)!=ZSTD){decode_block(x,buf,expected);continue;}
 x=complement(x);if(preflight)continue;memcpy(after+x.off-start,buf,x.cap);if(compact_magic(magic)){E8 y;ck(pack8(x,&y),"pack");memcpy(nx+j*sizeof y,&y,sizeof y);}else memcpy(nx+j*sizeof x,&x,sizeof x);}
 if(omp_get_thread_num()!=0)workspace_close();
 }
 uint64_t head[]={first,count,ioff,ni,start,nd};emit(head,sizeof head);if(!preflight){emit(ix,ni);emit(nx,ni);emit(old,nd);emit(after,nd);}free(old);free(after);free(ix);free(nx);if(preflight){cache_through(f,end);if(first+count==NB&&disk_file(f)){ck(!posix_fadvise(f,0,0,POSIX_FADV_DONTNEED),"planner final cache advisory");cache_cursor=0;}}ck(!fflush(stdout),"flush");}

int main(int argc,char **argv){
 workspace_open();if(argc==2&&!strcmp(argv[1],"extent")){extent();workspace_close();return 0;}
 if(argc==3&&!strcmp(argv[1],"serve")){
  int f=atoi(argv[2]);open_base(f);uint64_t ready=NB;emit(&ready,8);ck(!fflush(stdout),"ready flush");
  uint64_t q[3];size_t n;while((n=fread(q,1,sizeof q,stdin))!=0){ck(n==sizeof q&&q[2]<=1,"request");plan(f,q[0],q[1],q[2]);}ck(feof(stdin)&&!ferror(stdin),"request EOF");
 }else{ck(argc==4,"base fd start maxframes");int f=atoi(argv[1]);open_base(f);plan(f,strtoull(argv[2],0,10),strtoull(argv[3],0,10),0);}
 resident_close();workspace_close();return 0;
}
#endif
