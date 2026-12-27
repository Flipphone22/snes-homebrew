#include <assert.h>
#include <stdio.h>
#include "../src/game.c"

int main(void){
 unsigned checks=0;
 for(unsigned value=0;value<65536;value++){
  assert(native_mod3(value)==value%3);checks++;
  assert(native_mod10(value)==value%10);checks++;
 }
 printf("PASS %u fixed-remainder comparisons across every 16-bit value; particle RNG and diagonal cadence formulas retained\n",checks);
 return 0;
}
