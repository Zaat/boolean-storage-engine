#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <unistd.h>
#include <sys/stat.h>
#include <lz4.h>
#include <fcntl.h>
using namespace std;
constexpr size_t B=65536,N=256,W=B/8,T=W/4,U=8192;
using Block=array<uint8_t,B>;
uint64_t mix(uint64_t x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
double now(){return chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count();}
void die(const char*s){perror(s);exit(1);}
void io(int fd,void*p,size_t n,uint64_t off,bool wr){size_t d=0;while(d<n){ssize_t k=wr?pwrite(fd,(char*)p+d,n-d,off+d):pread(fd,(char*)p+d,n-d,off+d);if(k<=0)die("io");d+=k;}}
struct Rec{uint64_t off;uint32_t len;uint8_t type;};
struct Store{int fd;uint64_t end=0,rd=0,wr=0,reads=0,writes=0;array<Rec,N> idx{};array<uint8_t,B+T> tag{};array<char,LZ4_COMPRESSBOUND(B)> zip{};Store(){char p[]="/mnt/data/adaptive_v5_XXXXXX";fd=mkstemp(p);if(fd<0)die("mkstemp");unlink(p);}~Store(){close(fd);}
void put(size_t id,const Block&b){memset(tag.data(),0,T);size_t n=T;for(size_t j=0;j<W;j++){uint64_t x;memcpy(&x,b.data()+8*j,8);unsigned t=x==0?0:x==UINT64_MAX?1:2;tag[j/4]|=t<<(2*(j%4));if(t==2){memcpy(tag.data()+n,&x,8);n+=8;}}int z=LZ4_compress_default((const char*)b.data(),zip.data(),B,zip.size());const void*p=b.data();size_t len=B;uint8_t t=0;if(n<len){p=tag.data();len=n;t=1;}if(z>0&&(size_t)z<len){p=zip.data();len=z;t=2;}idx[id]={end,(uint32_t)len,t};io(fd,const_cast<void*>(p),len,end,true);end+=len;wr+=len;writes++;}
void get(size_t id,Block&b){auto r=idx[id];rd+=r.len;reads++;if(r.type==0){io(fd,b.data(),B,r.off,false);}else if(r.type==2){io(fd,zip.data(),r.len,r.off,false);if(LZ4_decompress_safe(zip.data(),(char*)b.data(),r.len,B)!=B)die("lz4 decode");}else{io(fd,tag.data(),r.len,r.off,false);size_t k=T;for(size_t j=0;j<W;j++){unsigned t=(tag[j/4]>>(2*(j%4)))&3;uint64_t x;if(t==0)x=0;else if(t==1)x=UINT64_MAX;else if(t==2&&k+8<=r.len){memcpy(&x,tag.data()+k,8);k+=8;}else die("tag decode");memcpy(b.data()+j*8,&x,8);}if(k!=r.len)die("tag length");}}
void sync(){if(fdatasync(fd))die("sync");}uint64_t live(){uint64_t n=0;for(auto&r:idx)n+=r.len;return n;}};
struct Entry{size_t id=SIZE_MAX;uint64_t age=0;bool dirty=false;Block b;};
int main(){vector<Block> original(N),expected;for(size_t i=0;i<N;i++)for(size_t j=0;j<W;j++){uint64_t x=mix(i*W+j);switch(i%4){case 0:x=0;break;case 1:x=(j%8)*0x0101010101010101ULL;break;case 2:if((x&3)==0)x=(x&4)?UINT64_MAX:0;break;}memcpy(original[i].data()+j*8,&x,8);}expected=original;vector<pair<size_t,size_t>> updates;for(size_t i=0;i<U;i++){auto x=mix(i+123456);size_t id=i%5?((x>>32)%16):(x>>32)%N;size_t bit=x%(B*8);updates.emplace_back(id,bit);expected[id][bit/8]^=1u<<(bit%8);}for(size_t cap:{0,4,16,64}){Store s;for(size_t i=0;i<N;i++)s.put(i,original[i]);s.sync();uint64_t initial=s.live();array<int,3> types{};for(auto&r:s.idx)types[r.type]++;s.rd=s.wr=s.reads=s.writes=0;vector<Entry> cache(cap);Block tmp;uint64_t hits=0,age=0;double t=now();for(auto [id,bit]:updates){if(!cap){s.get(id,tmp);tmp[bit/8]^=1u<<(bit%8);s.put(id,tmp);continue;}Entry*e=nullptr;for(auto&c:cache)if(c.id==id){e=&c;hits++;break;}if(!e){e=&*min_element(cache.begin(),cache.end(),[](auto&a,auto&b){return a.age<b.age;});if(e->dirty)s.put(e->id,e->b);s.get(id,e->b);e->id=id;}e->age=++age;e->b[bit/8]^=1u<<(bit%8);e->dirty=true;}for(auto&e:cache)if(e.dirty)s.put(e.id,e.b);s.sync();double sec=now()-t;uint64_t read=s.rd,write=s.wr,reads=s.reads,writes=s.writes,live=s.live(),end=s.end;Store compact;uint64_t errors=0;for(size_t i=0;i<N;i++){s.get(i,tmp);for(size_t j=0;j<B;j++)errors+=__builtin_popcount((unsigned)(tmp[j]^expected[i][j]));compact.put(i,tmp);}compact.sync();struct stat st;fstat(compact.fd,&st);uint64_t compact_errors=0;for(size_t i=0;i<N;i++){compact.get(i,tmp);for(size_t j=0;j<B;j++)compact_errors+=__builtin_popcount((unsigned)(tmp[j]^expected[i][j]));}printf("cache_blocks=%zu cache_bytes=%zu updates=%zu hits=%llu seconds=%.6f reads=%llu writes=%llu read_bytes=%llu write_bytes=%llu initial_live=%llu raw_blocks=%d tagged_blocks=%d lz4_blocks=%d final_live=%llu append_file_bytes=%llu compact_allocated=%llu errors=%llu compact_errors=%llu\n",cap,cap*B,U,(unsigned long long)hits,sec,(unsigned long long)reads,(unsigned long long)writes,(unsigned long long)read,(unsigned long long)write,(unsigned long long)initial,types[0],types[1],types[2],(unsigned long long)live,(unsigned long long)end,(unsigned long long)st.st_blocks*512,(unsigned long long)errors,(unsigned long long)compact_errors);fflush(stdout);if(errors||compact_errors)return 2;}}
