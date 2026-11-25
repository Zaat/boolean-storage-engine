#include <assert.h>
#include "v40_pool.h"
int main(void){V40Entry a[2];V40Pool p={a,0,2};uint64_t v;assert(v40_put(&p,4,7));assert(v40_put(&p,2,8));assert(!v40_put(&p,5,9));assert(p.n==2&&v40_get(&p,4,&v)&&v==7);assert(v40_put(&p,4,6));v40_invert(&p);assert(v40_get(&p,4,&v)&&v==~UINT64_C(6));return 0;}
