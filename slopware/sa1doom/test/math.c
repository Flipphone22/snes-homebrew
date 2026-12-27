// The algorithms of sa1/math.S against the engine's C, on the host
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
typedef int32_t fixed_t; typedef uint16_t u; typedef int16_t s;
static fixed_t ref(fixed_t a, fixed_t b){return (fixed_t)(((int64_t)a*b)>>16);}
static uint32_t mulu(u a,u b){return (uint32_t)a*b;}
static fixed_t orig(fixed_t a, fixed_t b){uint32_t neg=(a^b)<0?0xffff:0;uint32_t A=a<0?-(uint32_t)a:a,B=b<0?-(uint32_t)b:b;u alw=A,blw=B,ahw=A>>16,bhw=B>>16;
 uint32_t r=(mulu(ahw,bhw)<<16)+mulu(ahw,blw)+mulu(alw,bhw)+((mulu(alw,blw)+neg)>>16);return neg?-r:r;}
static uint32_t ms(u a,u b){return (int32_t)(s)a*(s)b;}
static fixed_t mine(fixed_t a, fixed_t b){u al=a,ah=(uint32_t)a>>16,bl=b,bh=(uint32_t)b>>16;u lo=ms(al,bl)>>16;if((s)al<0)lo+=bl;if((s)bl<0)lo+=al;
 uint32_t r=lo+ms(al,bh)+((s)al<0?(uint32_t)bh<<16:0)+ms(ah,bl)+((s)bl<0?(uint32_t)ah<<16:0)+(ms(ah,bh)<<16);return r;}
int main(void){uint32_t x=1;for(long i=0;i<50000000;i++){x^=x<<13;x^=x>>17;x^=x<<5;fixed_t a=(int32_t)x>>(i&31);x^=x<<13;x^=x>>17;x^=x<<5;fixed_t b=(int32_t)x>>(i>>5&31);
 if(orig(a,b)!=mine(a,b)||orig(a,b)!=ref(a,b)){printf("%d %d: %d %d %d\n",a,b,orig(a,b),mine(a,b),ref(a,b));return 1;}}puts("FixedMul: 50000000 products agree");}
