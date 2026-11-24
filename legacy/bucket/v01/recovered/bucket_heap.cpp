#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <chrono>
#include <vector>
#include <algorithm>
#include <sys/mman.h>
#include <omp.h>
#include <cstring>
using U=uint64_t; using C=std::chrono::steady_clock;
U mix(U x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
double elapsed(C::time_point t){return std::chrono::duration<double>(C::now()-t).count();}
int main(int argc,char**argv){ U n=argc>1?strtoull(argv[1],0,10):100000000; constexpr U bytes=2ULL<<30, words=bytes/8, bits=bytes*8; constexpr unsigned B=256; U *h=(U*)mmap(0,bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0); if(h==MAP_FAILED)return 1; madvise(h,bytes,MADV_HUGEPAGE); memset(h,0,bytes); auto t=C::now(); for(U i=0;i<n;i++){U a=mix(i)&(bits-1);h[a>>6]^=1ULL<<(a&63);} printf("N=%lu direct %.6f s\n",n,elapsed(t)); fflush(stdout); U count=0,hash=0; for(U i=0;i<words;i++){count+=__builtin_popcountll(h[i]);hash^=mix(h[i]^i);} printf("reference popcount=%lu hash=%016lx\n",count,hash); memset(h,0,bytes);
// Store only low 26 address bits; high 8 bits implicit in bucket. Batch to bound RAM.
U batch=25000000; std::vector<uint32_t> v(std::min(batch,n)); for(int threads:{1,2,4}){ memset(h,0,bytes); double partition=0,update=0; for(U start=0;start<n;start+=batch){U len=std::min(batch,n-start); U c[B]={},p[B+1]={},w[B]={};t=C::now(); for(U i=0;i<len;i++) c[(mix(start+i)&(bits-1))>>26]++; for(unsigned b=0;b<B;b++)p[b+1]=p[b]+c[b],w[b]=p[b]; for(U i=0;i<len;i++){U a=mix(start+i)&(bits-1);v[w[a>>26]++]=a&((1ULL<<26)-1);}partition+=elapsed(t);t=C::now();
#pragma omp parallel for num_threads(threads) schedule(static)
for(unsigned b=0;b<B;b++){U *base=h+((U)b<<20);for(U j=p[b];j<p[b+1];j++){U a=v[j];base[a>>6]^=1ULL<<(a&63);}}update+=elapsed(t);} U ct=0,hs=0;for(U i=0;i<words;i++){ct+=__builtin_popcountll(h[i]);hs^=mix(h[i]^i);}printf("threads=%d partition=%.6f update=%.6f total=%.6f popcount=%lu hash=%016lx verified=%s\n",threads,partition,update,partition+update,ct,hs,(ct==count&&hs==hash)?"yes":"NO");fflush(stdout);if(ct!=count||hs!=hash)return 2;}munmap(h,bytes);}
