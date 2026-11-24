#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <sys/mman.h>
#include <sys/resource.h>
#include <omp.h>
#include <immintrin.h>
using U=uint64_t;using C=std::chrono::steady_clock;
constexpr U bytes=2ULL<<30,words=bytes/8,bits=bytes*8;
U mix(U x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
double sec(C::time_point t){return std::chrono::duration<double>(C::now()-t).count();}
struct Digest{U count,hash;};
Digest digest(U*h){U c=0,k=0;
#pragma omp parallel for num_threads(4) reduction(+:c) reduction(^:k)
for(U i=0;i<words;i++){c+=__builtin_popcountll(h[i]);k^=mix(h[i]^i);}return{c,k};}
void clear(U*h){
#pragma omp parallel for num_threads(4)
for(U i=0;i<words;i++)h[i]=0;}
static inline __m512i mix8(U i){auto x=_mm512_add_epi64(_mm512_set_epi64(i+7,i+6,i+5,i+4,i+3,i+2,i+1,i),_mm512_set1_epi64(0x9e3779b97f4a7c15ULL));x=_mm512_mullo_epi64(_mm512_xor_si512(x,_mm512_srli_epi64(x,30)),_mm512_set1_epi64(0xbf58476d1ce4e5b9ULL));x=_mm512_mullo_epi64(_mm512_xor_si512(x,_mm512_srli_epi64(x,27)),_mm512_set1_epi64(0x94d049bb133111ebULL));return _mm512_xor_si512(x,_mm512_srli_epi64(x,31));}
void run(U*h,U n,int shift,U batch,int mode,int rep,Digest ref){int th=4;U B=bits>>shift,mask=(1ULL<<shift)-1,avg=(std::min(batch,n)+th*B-1)/(th*B),cap=avg+avg/3+128,entries=th*B*cap;std::vector<uint32_t> v(entries),counts(th*B);double part=0,upd=0;clear(h);auto wall=C::now();
for(U start=0;start<n;start+=batch){U len=std::min(batch,n-start);auto t=C::now();
#pragma omp parallel num_threads(4)
{int id=omp_get_thread_num();U lo=start+len*id/th,hi=start+len*(id+1)/th;auto*c=counts.data()+id*B;auto*p=v.data()+id*B*cap;std::fill_n(c,B,0);auto put=[&](U a){a&=bits-1;U b=a>>shift;U j=c[b]++;if(j>=cap){fprintf(stderr,"bucket overflow\n");abort();}p[b*cap+j]=a&mask;};if(mode==1){U i=lo;alignas(64) U a[8];for(;i+8<=hi;i+=8){_mm512_store_si512(a,mix8(i));for(int j=0;j<8;j++)put(a[j]);}for(;i<hi;i++)put(mix(i));}else for(U i=lo;i<hi;i++)put(mix(i));}
part+=sec(t);t=C::now();
#pragma omp parallel for num_threads(4) schedule(static)
for(U b=0;b<B;b++){U*base=h+(b<<(shift-6));for(int id=0;id<th;id++){U k=id*B+b;auto*p=v.data()+k*cap;U len=counts[k];U i=0;if(mode==2)for(;i+16<len;i++){__builtin_prefetch(base+(p[i+16]>>6),1,1);U a=p[i];base[a>>6]^=1ULL<<(a&63);}for(;i<len;i++){U a=p[i];base[a>>6]^=1ULL<<(a&63);}}}upd+=sec(t);}
double total=sec(wall);auto d=digest(h);bool ok=d.count==ref.count&&d.hash==ref.hash;struct rusage r;getrusage(RUSAGE_SELF,&r);printf("n=%lu bucket_KiB=%lu batch=%lu mode=%s rep=%d partition=%.6f update=%.6f total=%.6f buffer_bytes=%lu popcount=%lu hash=%016lx peak_RSS_KiB=%ld verified=%s\n",n,(1ULL<<(shift-3))/1024,batch,mode==0?"scalar":mode==1?"simd":"prefetch",rep,part,upd,total,entries*4+counts.size()*4,d.count,d.hash,r.ru_maxrss,ok?"yes":"NO");fflush(stdout);if(!ok)exit(2);}
int main(int argc,char**argv){U n=argc>1?strtoull(argv[1],nullptr,10):200000000;omp_set_dynamic(0);U*h=(U*)mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(h==MAP_FAILED)return 1;int mad=madvise(h,bytes,MADV_HUGEPAGE);clear(h);printf("heap_bytes=%lu n=%lu hugepage_hint=%d\n",bytes,n,mad);fflush(stdout);auto t=C::now();for(U i=0;i<n;i++){U a=mix(i)&(bits-1);h[a>>6]^=1ULL<<(a&63);}double direct=sec(t);auto ref=digest(h);printf("direct=%.6f popcount=%lu hash=%016lx\n",direct,ref.count,ref.hash);fflush(stdout);for(int shift:{21,23,25,26,28})run(h,n,shift,16000000,0,1,ref);for(U batch:{4000000ULL,32000000ULL,64000000ULL})run(h,n,23,batch,0,1,ref);for(int shift:{21,23,25,26})run(h,n,shift,16000000,1,1,ref);for(int shift:{23,26})run(h,n,shift,16000000,2,1,ref);for(int r=2;r<=3;r++){run(h,n,23,16000000,0,r,ref);run(h,n,23,16000000,1,r,ref);run(h,n,26,16000000,0,r,ref);}munmap(h,bytes);}
