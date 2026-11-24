#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <sys/mman.h>
#include <sys/resource.h>
#include <omp.h>
using U=uint64_t;using C=std::chrono::steady_clock;
constexpr U bytes=2ULL<<30,words=bytes/8,bits=bytes*8,batch=25000000;
U mix(U x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
double sec(C::time_point t){return std::chrono::duration<double>(C::now()-t).count();}
struct Digest{U count,hash;};
Digest digest(U*h){U c=0,k=0;
#pragma omp parallel for num_threads(4) reduction(+:c) reduction(^:k)
for(U i=0;i<words;i++){c+=__builtin_popcountll(h[i]);k^=mix(h[i]^i);}return{c,k};}
void clear(U*h){
#pragma omp parallel for num_threads(4)
for(U i=0;i<words;i++)h[i]=0;}
void run(U*h,U n,int th,int shift,bool packed,bool combine,Digest ref){U B=bits>>shift,mask=(1ULL<<shift)-1,S=B*th;unsigned width=packed?shift:32;std::vector<U> c(S),p(S),w(S),acc(S);std::vector<unsigned> used(S);std::vector<U> v((std::min(n,batch)*width+63)/64+S);double part=0,upd=0;U hits=0,maxbuf=0;clear(h);
for(U start=0;start<n;start+=batch){U len=std::min(batch,n-start);auto t=C::now();std::fill(c.begin(),c.end(),0);
#pragma omp parallel num_threads(th)
{int id=omp_get_thread_num();U lo=len*id/th,hi=len*(id+1)/th;for(U i=lo;i<hi;i++)c[id*B+((mix(start+i)&(bits-1))>>shift)]++;}
U off=0;for(U k=0;k<S;k++){p[k]=w[k]=off;off+=(c[k]*width+63)/64;acc[k]=0;used[k]=0;}maxbuf=std::max(maxbuf,off*8);
#pragma omp parallel num_threads(th)
{int id=omp_get_thread_num();U lo=len*id/th,hi=len*(id+1)/th,base=id*B;for(U i=lo;i<hi;i++){U a=mix(start+i)&(bits-1),k=base+(a>>shift),x=a&mask;unsigned u=used[k];acc[k]|=x<<u;if(u+width>=64){v[w[k]++]=acc[k];acc[k]=(u+width==64)?0:x>>(64-u);used[k]=u+width-64;}else used[k]=u+width;}for(U b=0;b<B;b++){U k=base+b;if(used[k])v[w[k]++]=acc[k];}}
part+=sec(t);t=C::now();U lh=0;
#pragma omp parallel for num_threads(th) schedule(static) reduction(+:lh)
for(U b=0;b<B;b++){U*base=h+(b<<(shift-6));constexpr U K=1024;U tag[K],val[K];if(combine){std::fill_n(tag,K,~0ULL);std::fill_n(val,K,0);}for(int id=0;id<th;id++){U k=id*B+b;const U*src=v.data()+p[k];U a=0;unsigned u=0;for(U j=0;j<c[k];j++){U x;if(u<width){U next=*src++;if(u==0){x=next&mask;a=next>>width;u=64-width;}else{x=(a|(next<<u))&mask;a=next>>(width-u);u=64-(width-u);}}else{x=a&mask;a>>=width;u-=width;}U word=x>>6,bit=1ULL<<(x&63);if(!combine)base[word]^=bit;else{U slot=word&(K-1);if(tag[slot]==word){val[slot]^=bit;lh++;}else{if(tag[slot]!=~0ULL)base[tag[slot]]^=val[slot];tag[slot]=word;val[slot]=bit;}}}}if(combine)for(U k=0;k<K;k++)if(tag[k]!=~0ULL)base[tag[k]]^=val[k];}upd+=sec(t);hits+=lh;}
auto d=digest(h);bool ok=d.count==ref.count&&d.hash==ref.hash;struct rusage r;getrusage(RUSAGE_SELF,&r);printf("n=%lu threads=%d bucket_MiB=%.2f width=%u combine=%d partition=%.6f update=%.6f total=%.6f buffer_bytes=%lu merged=%lu popcount=%lu hash=%016lx peak_RSS_KiB=%ld verified=%s\n",n,th,(1ULL<<(shift-3))/1048576.,width,combine,part,upd,part+upd,maxbuf,hits,d.count,d.hash,r.ru_maxrss,ok?"yes":"NO");fflush(stdout);if(!ok)exit(2);}
int main(int argc,char**argv){U n=argc>1?strtoull(argv[1],nullptr,10):100000000;omp_set_dynamic(0);U*h=(U*)mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(h==MAP_FAILED)return 1;int mad=madvise(h,bytes,MADV_HUGEPAGE);clear(h);printf("heap_bytes=%lu n=%lu batch=%lu hugepage_hint=%d\n",bytes,n,batch,mad);fflush(stdout);auto t=C::now();for(U i=0;i<n;i++){U a=mix(i)&(bits-1);h[a>>6]^=1ULL<<(a&63);}double direct=sec(t);auto ref=digest(h);printf("direct=%.6f popcount=%lu hash=%016lx\n",direct,ref.count,ref.hash);fflush(stdout);if(n<1000000000){for(int th:{1,2,4})run(h,n,th,26,false,false,ref);for(int shift:{23,24,26,28})run(h,n,4,shift,true,false,ref);run(h,n,4,26,false,true,ref);}else{run(h,n,2,26,false,false,ref);run(h,n,4,26,false,false,ref);run(h,n,4,24,true,false,ref);}munmap(h,bytes);}
