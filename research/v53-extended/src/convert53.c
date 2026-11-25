/* Disposable migration helper: reads authoritative RUN6 blocks from stdin,
 * emits new mode/length and compressed payload. No generator or oracle. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BLK 4096UL
#define W (BLK/8)
#define BB (BLK*8UL)
#include "run6.h"
#include "pair3.h"
int main(void){uint8_t src[BLK+16],dst[BLK+16];uint64_t a[W],b[W];uint32_t h[2];size_t got;
while((got=fread(h,1,sizeof h,stdin))!=0){if(got!=sizeof h||h[0]!=3||h[1]>sizeof src||!h[1]||fread(src,1,h[1],stdin)!=h[1]||!run6_decode(src,h[1],a))return 2;
size_t n=pair3_encode(a,dst,h[1]);uint8_t *p=src;if(n&&((n+7)&~7UL)<((h[1]+7)&~7UL)){if(!pair3_decode(dst,n,b)||memcmp(a,b,BLK))return 3;h[0]=4;h[1]=n;p=dst;}
if(fwrite(h,1,sizeof h,stdout)!=sizeof h||fwrite(p,1,h[1],stdout)!=h[1])return 4;}
return ferror(stdin)||fflush(stdout)?5:0;}
