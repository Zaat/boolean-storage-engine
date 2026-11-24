#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <sys/mman.h>
#include <sys/resource.h>
#include <omp.h>
#include <barrier>
#include <thread>
using U=uint64_t; using C=std::chrono::steady_clock;
constexpr U bytes=2ULL<<30, words=bytes/8,bits=bytes*8;
static inline U mix(U x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
double sec(C::time_point t){return std::chrono::duration<double>(C::now()-t).count();}
struct Digest{U count,hash;};
Digest digest(U*h){U c=0,k=0;
#pragma omp parallel for num_threads(4) reduction(+:c) reduction(^:k)
for(U i=0;i<words;i++){c+=__builtin_popcountll(h[i]);k^=mix(h[i]^i);}return{c,k};}
void clear(U*h){
#pragma omp parallel for num_threads(4)
for(U i=0;i<words;i++)h[i]=0;}
void* map(U size){void*p=mmap(nullptr,size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(p==MAP_FAILED){perror("mmap");exit(1);}madvise(p,size,MADV_HUGEPAGE);return p;}
static inline uint32_t load(const unsigned char*p){uint32_t a;memcpy(&a,p,4);return a;}
static inline void store(unsigned char*p,uint32_t a){memcpy(p,&a,4);}
template<int W> static inline uint32_t get(const unsigned char*p,U i){U bit=i*W;return (load(p+(bit>>3))>>(bit&7))&((1U<<W)-1);}
template<int W> static inline void put(unsigned char*p,U i,uint32_t v){U bit=i*W;auto*q=p+(bit>>3);unsigned sh=bit&7;uint32_t prior=sh?(q[0]&((1U<<sh)-1)):0;store(q,prior|(v<<sh));}
template<int W> void apply(U*base,const unsigned char*p,U len,int pf){U i=0;for(;i+(U)pf<len;i++){U b=get<W>(p,i+pf);__builtin_prefetch(base+(b>>6),1,1);U a=get<W>(p,i);base[a>>6]^=1ULL<<(a&63);}for(;i<len;i++){U a=get<W>(p,i);base[a>>6]^=1ULL<<(a&63);}}
template<int width> void run(U*h,U n,int shift,U batch,int pf,Digest ref,int reps){constexpr int th=4;U B=bits>>shift,mask=(1ULL<<shift)-1,avg=(std::min(batch,n)+th*B-1)/(th*B),cap=avg+avg/32+128;U stride=((cap*width+7)/8+4+63)&~63ULL,sz=th*B*stride;auto*v=(unsigned char*)map(sz);std::vector<uint32_t> counts(th*B);for(int r=0;r<reps;r++){clear(h);double part=0,upd=0;auto wall=C::now();for(U start=0;start<n;start+=batch){U len=std::min(batch,n-start);auto t=C::now();
#pragma omp parallel num_threads(4)
{int id=omp_get_thread_num();U lo=start+len*id/th,hi=start+len*(id+1)/th;auto*c=counts.data()+id*B;auto*p=v+id*B*stride;std::fill_n(c,B,0);for(U i=lo;i<hi;i++){U a=mix(i)&(bits-1),b=a>>shift,j=c[b]++;if(j>=cap){fprintf(stderr,"overflow\n");abort();}put<width>(p+b*stride,j,a&mask);}}
part+=sec(t);t=C::now();
#pragma omp parallel for num_threads(4) schedule(static)
for(U b=0;b<B;b++){U*base=h+(b<<(shift-6));for(int k=0;k<th;k++)apply<width>(base,v+(k*B+b)*stride,counts[k*B+b],pf);}upd+=sec(t);}
double total=sec(wall);auto d=digest(h);bool ok=d.count==ref.count&&d.hash==ref.hash;struct rusage ru;getrusage(RUSAGE_SELF,&ru);printf("n=%lu packed_bits=%d bucket_KiB=%lu batch=%lu pf=%d rep=%d partition=%.6f update=%.6f total=%.6f buffer_bytes=%lu popcount=%lu hash=%016lx peak_RSS_KiB=%ld verified=%s\n",n,width,(1ULL<<(shift-3))/1024,batch,pf,r+1,part,upd,total,sz,d.count,d.hash,ru.ru_maxrss,ok?"yes":"NO");fflush(stdout);if(!ok)exit(2);}munmap(v,sz);}

void pipeline(U*h,U n,int shift,U batch,int P,int pf,Digest ref,int reps){int Q=4-P;U B=bits>>shift,mask=(1ULL<<shift)-1,avg=(batch+P*B-1)/(P*B),cap=avg+avg/16+256,stride=(cap*3+4+63)&~63ULL,sz=P*B*stride;unsigned char*v[2]={(unsigned char*)map(sz),(unsigned char*)map(sz)};std::vector<uint32_t> counts[2]={std::vector<uint32_t>(P*B),std::vector<uint32_t>(P*B)};U nb=(n+batch-1)/batch;for(int r=0;r<reps;r++){clear(h);auto wall=C::now();std::barrier sync(4);std::vector<std::thread> ts;for(int id=0;id<4;id++)ts.emplace_back([&,id]{for(U j=0;j<=nb;j++){if(id<P&&j<nb){U start=j*batch,len=std::min(batch,n-start),lo=start+len*id/P,hi=start+len*(id+1)/P;auto*c=counts[j&1].data()+id*B;auto*p=v[j&1]+id*B*stride;std::fill_n(c,B,0);for(U i=lo;i<hi;i++){U a=mix(i)&(bits-1),b=a>>shift,k=c[b]++;if(k>=cap){fprintf(stderr,"overflow\n");abort();}put<24>(p+b*stride,k,a&mask);}}else if(id>=P&&j>0){int prev=(j-1)&1,tid=id-P;for(U b=B*tid/Q;b<B*(tid+1)/Q;b++){U*base=h+(b<<(shift-6));for(int k=0;k<P;k++)apply<24>(base,v[prev]+(k*B+b)*stride,counts[prev][k*B+b],pf);}}sync.arrive_and_wait();}});for(auto&t:ts)t.join();double total=sec(wall);auto d=digest(h);bool ok=d.count==ref.count&&d.hash==ref.hash;struct rusage ru;getrusage(RUSAGE_SELF,&ru);printf("n=%lu pipeline=%d+%d bucket_KiB=%lu batch=%lu rep=%d total=%.6f buffer_bytes=%lu popcount=%lu hash=%016lx peak_RSS_KiB=%ld verified=%s\n",n,P,Q,1ULL<<(shift-13),batch,r+1,total,2*sz,d.count,d.hash,ru.ru_maxrss,ok?"yes":"NO");fflush(stdout);if(!ok)exit(2);}munmap(v[0],sz);munmap(v[1],sz);}
int main(int argc,char**argv){U n=argc>1?strtoull(argv[1],nullptr,10):800000000;omp_set_dynamic(0);U*h=(U*)map(bytes);clear(h);printf("heap_bytes=%lu n=%lu\n",bytes,n);fflush(stdout);auto t=C::now();for(U i=0;i<n;i++){U a=mix(i)&(bits-1);h[a>>6]^=1ULL<<(a&63);}double direct=sec(t);auto ref=digest(h);printf("direct=%.6f popcount=%lu hash=%016lx\n",direct,ref.count,ref.hash);fflush(stdout);run<24>(h,n,23,300000000,32,ref,2);run<24>(h,n,24,300000000,32,ref,2);for(int p:{1,2,3})pipeline(h,n,23,100000000,p,32,ref,2);pipeline(h,n,24,100000000,2,32,ref,2);pipeline(h,n,23,150000000,2,32,ref,2);munmap(h,bytes);}
