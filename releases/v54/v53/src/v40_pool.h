#ifndef V40_POOL_H
#define V40_POOL_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
/* Sorted full replacement words, never an XOR delta or generated value.
 * Callers own capacity, serialization and synchronization of base mutations. */
typedef struct { uint64_t word, value; } V40Entry;
typedef struct { V40Entry *a; size_t n, cap; } V40Pool;
static inline size_t v40_lower(const V40Pool *p,uint64_t word){size_t l=0,h=p->n;while(l<h){size_t m=l+(h-l)/2;if(p->a[m].word<word)l=m+1;else h=m;}return l;}
static inline int v40_get(const V40Pool*p,uint64_t word,uint64_t*v){size_t i=v40_lower(p,word);if(i==p->n||p->a[i].word!=word)return 0;*v=p->a[i].value;return 1;}
static inline int v40_put(V40Pool*p,uint64_t word,uint64_t value){size_t i=v40_lower(p,word);if(i<p->n&&p->a[i].word==word){p->a[i].value=value;return 1;}if(p->n==p->cap)return 0;memmove(p->a+i+1,p->a+i,(p->n-i)*sizeof(*p->a));p->a[i]=(V40Entry){word,value};p->n++;return 1;}
static inline void v40_apply(const V40Pool*p,uint64_t base,uint64_t*words,size_t n){size_t i=v40_lower(p,base);for(;i<p->n&&p->a[i].word-base<n;i++)words[p->a[i].word-base]=p->a[i].value;}
static inline void v40_invert(V40Pool*p){for(size_t i=0;i<p->n;i++)p->a[i].value=~p->a[i].value;}
/* Native-endian v1 sidecar. Checksum detects accidental corruption, not authentication.
 * No crash atomicity: caller must not claim transactional durability. */
typedef struct {uint64_t magic,words,n,checksum;} V40Header;
#define V40_MAGIC UINT64_C(0x31504f4f50303456)
static inline uint64_t v40_checksum(const V40Pool*p,uint64_t words){uint64_t h=UINT64_C(14695981039346656037);const unsigned char*a=(const unsigned char*)p->a;for(size_t i=0;i<p->n*sizeof(*p->a);i++){h^=a[i];h*=UINT64_C(1099511628211);}return h^words^(uint64_t)p->n;}
static inline int v40_io(int fd,void*b,size_t n,int wr){size_t d=0;while(d<n){ssize_t r=wr?write(fd,(char*)b+d,n-d):read(fd,(char*)b+d,n-d);if(r<0&&errno==EINTR)continue;if(r<=0)return 0;d+=(size_t)r;}return 1;}
static inline int v40_save(int fd,const V40Pool*p,uint64_t words){V40Header h={V40_MAGIC,words,p->n,v40_checksum(p,words)};return lseek(fd,0,SEEK_SET)==0&&v40_io(fd,&h,sizeof h,1)&&v40_io(fd,p->a,p->n*sizeof(*p->a),1)&&ftruncate(fd,sizeof h+p->n*sizeof(*p->a))==0&&fdatasync(fd)==0;}
static inline int v40_load(int fd,V40Pool*p,uint64_t words){V40Header h;struct stat st;p->n=0;if(lseek(fd,0,SEEK_SET)!=0||!v40_io(fd,&h,sizeof h,0)||h.magic!=V40_MAGIC||h.words!=words||h.n>p->cap||fstat(fd,&st)||st.st_size<0||(uint64_t)st.st_size!=sizeof h+h.n*sizeof(*p->a)||!v40_io(fd,p->a,h.n*sizeof(*p->a),0))return 0;p->n=h.n;for(size_t i=0;i<p->n;i++)if(p->a[i].word>=words||(i&&p->a[i-1].word>=p->a[i].word)){p->n=0;return 0;}if(v40_checksum(p,words)!=h.checksum){p->n=0;return 0;}return 1;}
#endif
