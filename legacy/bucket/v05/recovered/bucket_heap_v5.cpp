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
void apply(U*base,uint32_t*p,U len,int mode){U i=0;
if(mode==2)for(;i+32<len;i++){__builtin_prefetch(base+(p[i+32]>>6),1,1);U a=p[i];base[a>>6]^=1ULL<<(a&63);}
if(mode==3)for(;i+8<=len;i+=8){auto a=_mm512_cvtepu32_epi64(_mm256_loadu_si256((const __m256i*)(p+i)));auto idx=_mm512_srli_epi64(a,6);auto cf=_mm512_conflict_epi64(idx);if(_mm512_test_epi64_mask(cf,cf)){for(int j=0;j<8;j++){U x=p[i+j];base[x>>6]^=1ULL<<(x&63);}continue;}auto x=_mm512_i64gather_epi64(idx,base,8);auto m=_mm512_sllv_epi64(_mm512_set1_epi64(1),_mm512_and_si512(a,_mm512_set1_epi64(63)));_mm512_i64scatter_epi64(base,idx,_mm512_xor_si512(x,m),8);}
if(mode==4)for(;i+8<=len;i+=8)for(int j=0;j<8;j++){U a=p[i+j];base[a>>6]^=1ULL<<(a&63);}
for(;i<len;i++){U a=p[i];base[a>>6]^=1ULL<<(a&63);}}
void run(U*h,U n,int shift,U batch,int mode,int rep,Digest ref){int th=4;U B=bits>>shift,mask=(1ULL<<shift)-1,avg=(std::min(batch,n)+th*B-1)/(th*B),cap=(avg+avg/16+128+15)&~15ULL,entries=th*B*cap;uint32_t* v=(uint32_t*)mmap(nullptr,entries*4,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(v==MAP_FAILED)abort();madvise(v,entries*4,MADV_HUGEPAGE);std::vector<uint32_t> counts(th*B);double part=0,upd=0;clear(h);auto wall=C::now();
for(U start=0;start<n;start+=batch){U len=std::min(batch,n-start);auto t=C::now();
#pragma omp parallel num_threads(4)
{int id=omp_get_thread_num();U lo=start+len*id/th,hi=start+len*(id+1)/th;auto*c=counts.data()+id*B;auto*p=v+id*B*cap;std::fill_n(c,B,0);auto* stage=(uint32_t*)aligned_alloc(64,B*64); if(!stage)abort();
auto put=[&](U a){a&=bits-1;U b=a>>shift;U j=c[b]++;if(j>=cap){fprintf(stderr,"bucket overflow\n");abort();}if(mode<6){p[b*cap+j]=a&mask;return;}U r=j&15;stage[b*16+r]=a&mask;if(r==15){auto x=_mm512_load_si512(stage+b*16);if(mode==7||mode==9)_mm512_stream_si512((__m512i*)(p+b*cap+j-15),x);else _mm512_store_si512(p+b*cap+j-15,x);}};if(mode==1||mode>=8){U i=lo;alignas(64) U a[8];for(;i+8<=hi;i+=8){_mm512_store_si512(a,mix8(i));for(int j=0;j<8;j++)put(a[j]);}for(;i<hi;i++)put(mix(i));}else for(U i=lo;i<hi;i++)put(mix(i));if(mode>=6){if(mode==7||mode==9)_mm_sfence();for(U b=0;b<B;b++){U j=c[b];std::copy_n(stage+b*16,j&15,p+b*cap+(j&~15ULL));}}free(stage);}
part+=sec(t);t=C::now();
#pragma omp parallel for num_threads(4) schedule(static)
for(U b=0;b<B;b++){U*base=h+(b<<(shift-6));if(mode==5){constexpr int ss=19;U S=1ULL<<(shift-ss);std::vector<uint32_t> cnt(S+1),pos(S);U total=0;for(int k=0;k<th;k++){auto*q=v+(k*B+b)*cap;U m=counts[k*B+b];total+=m;for(U j=0;j<m;j++)cnt[(q[j]>>ss)+1]++;}for(U z=1;z<=S;z++)cnt[z]+=cnt[z-1];std::copy_n(cnt.data(),S,pos.data());std::vector<uint32_t> tmp(total);for(int k=0;k<th;k++){auto*q=v+(k*B+b)*cap;U m=counts[k*B+b];for(U j=0;j<m;j++){uint32_t a=q[j];tmp[pos[a>>ss]++]=a;}}for(U z=0;z<S;z++)apply(base,tmp.data()+cnt[z],cnt[z+1]-cnt[z],4);}else for(int k=0;k<th;k++)apply(base,v+(k*B+b)*cap,counts[k*B+b],mode>=6?2:mode);}upd+=sec(t);}
double total=sec(wall);auto d=digest(h);bool ok=d.count==ref.count&&d.hash==ref.hash;struct rusage r;getrusage(RUSAGE_SELF,&r);printf("n=%lu bucket_KiB=%lu batch=%lu mode=%s rep=%d partition=%.6f update=%.6f total=%.6f buffer_bytes=%lu popcount=%lu hash=%016lx peak_RSS_KiB=%ld verified=%s\n",n,(1ULL<<(shift-3))/1024,batch,(const char*[]){"scalar","simd_gen","prefetch32","gather_scatter","unroll8","two_level","buffer_cached","buffer_nt","simd_buffer_cached","simd_buffer_nt"}[mode],rep,part,upd,total,entries*4+counts.size()*4,d.count,d.hash,r.ru_maxrss,ok?"yes":"NO");fflush(stdout);if(!ok)exit(2);munmap(v,entries*4);}
int main(int argc,char**argv){U n=argc>1?strtoull(argv[1],nullptr,10):200000000;omp_set_dynamic(0);U*h=(U*)mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(h==MAP_FAILED)return 1;int mad=madvise(h,bytes,MADV_HUGEPAGE);clear(h);printf("heap_bytes=%lu n=%lu hugepage_hint=%d\n",bytes,n,mad);fflush(stdout);auto t=C::now();for(U i=0;i<n;i++){U a=mix(i)&(bits-1);h[a>>6]^=1ULL<<(a&63);}double direct=sec(t);auto ref=digest(h);printf("direct=%.6f popcount=%lu hash=%016lx\n",direct,ref.count,ref.hash);fflush(stdout);for(int r=1;r<=2;r++){for(int shift:{24,25,26})for(int mode:{2,6,7,8,9})run(h,n,shift,200000000,mode,r,ref);}munmap(h,bytes);}
