/* V54 experimental relocation worker. Base immutable; no generator reads. */
#define main benchmark_main
#include "staged54.c"
#undef main
#include "resident_index54.h"
/* Keep the existing text protocol, but process complete bounded frames. */
static void hexout(const uint8_t *p,size_t n){
 static const char digits[]="0123456789abcdef";char line[2*BLK+1];
 ck(n<=BLK,"hex output size");
 for(size_t j=0;j<n;j++){line[2*j]=digits[p[j]>>4];line[2*j+1]=digits[p[j]&15];}
 line[2*n]='\n';ck(fwrite(line,1,2*n+1,stdout)==2*n+1&&!fflush(stdout),"hex output");
}
static unsigned nibble(unsigned c){
 if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;
 if(c>='A'&&c<='F')return c-'A'+10;ck(0,"hex digit");return 0;
}
static void hexin(uint8_t *p,size_t n){
 unsigned char line[2*BLK];int c;ck(n>0&&n<=BLK,"hex input size");
 do{c=getchar();}while(c==' '||c=='\t');ck(c!=EOF,"hex input");line[0]=(unsigned char)c;
 ck(fread(line+1,1,2*n-1,stdin)==2*n-1,"hex input length");
 c=getchar();ck(c=='\n',"hex input terminator");
 for(size_t j=0;j<n;j++)p[j]=(uint8_t)((nibble(line[2*j])<<4)|nibble(line[2*j+1]));
}
int main(int argc,char **argv){
 ck(argc==2,"base fd");int f=atoi(argv[1]);Header h;io(f,&h,sizeof h,0,0);
 ck((h.magic==MAGIC53||compact_magic(h.magic))&&h.block_bytes==BLK&&h.bits&&h.bits%(GEN_BYTES*8UL)==0&&h.bits/(GEN_BYTES*8UL)<=8000&&h.count==h.bits/BB,"header");
 magic=h.magic;corpus_blocks=h.bits/(GEN_BYTES*8UL);workspace_open();resident_open(f);
 printf("READY %"PRIu64"\n",h.bits);fflush(stdout);
 char op;size_t i,n;unsigned mode;
 while(scanf(" %c",&op)==1){
  if(op=='B'){ck(scanf("%zu",&i)==1&&i<NB,"base frame");E x=resident_get(i);io(f,buf,LEN(x),x.off,0);memset(buf+LEN(x),0,64);decode_block(x,buf,plain);hexout((uint8_t*)plain,BLK);}
  else if(op=='D'){ck(scanf("%u %zu",&mode,&n)==2&&mode<=maxmode(magic)&&n>0&&n<=BLK,"decode extent");hexin(buf,n);memset(buf+n,0,64);E x={0,0,pad8(n)};SETLEN(x,n,mode);if(mode==RAW)ck(n==BLK,"raw len");decode_block(x,buf,plain);hexout((uint8_t*)plain,BLK);}
  else if(op=='E'){ck(scanf("%u",&mode)==1&&(mode==3||(mode>=4&&mode<=maxmode(magic)&&compact_magic(magic))),"encode mode");hexin((uint8_t*)expected,BLK);E x=choose(expected,0,mode);if(mode==7&&MODE(x)==ZSTD&&x.cap!=pad8(LEN(x))){avoid_zstd=1;x=choose(expected,0,mode);avoid_zstd=0;}else if(mode==7&&MODE(x)==ZSTD){for(size_t j=0;j<W;j++)invwords[j]=~expected[j];size_t nn=compress_z(inverse,invwords);if(pad8(nn)!=pad8(LEN(x))){avoid_zstd=1;x=choose(expected,0,mode);avoid_zstd=0;}}ck(x.cap<=BLK,"slot cap");printf("%u %u ",MODE(x),LEN(x));hexout(buf,LEN(x));}
  else ck(0,"command");
 }
 ck(feof(stdin)&&!ferror(stdin),"input");resident_close();workspace_close();return 0;
}
