#include <stdint.h>
#include <stdio.h>
typedef struct {
    uint64_t off:48,n:16;
}
E;
int main(){
    E e={
        .off=31949889536ULL,.n=12345
    };
    uint64_t bad=((e.off/8)<<24)|1,good=(((uint64_t)e.off/8)<<24)|1;
    printf("offset=%lu narrow_key=%lu wide_key=%lu narrow_decoded=%lu wide_decoded=%lu\n",(uint64_t)e.off,bad,good,(bad>>24)*8,(good>>24)*8);
    return (good>>24)*8!=e.off;
}
