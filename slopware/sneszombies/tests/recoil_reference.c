#include <assert.h>
#include <stdio.h>
#include "../src/game.c"

int main(void){
 unsigned count=0;
 for(unsigned wave=0;wave<256;wave++){
  unsigned scale=wave<10?8:wave<20?7:wave<30?6:wave<40?5:4;
  g.wave=wave;
  for(unsigned power=0;power<256;power++){
   /* Original variable-multiply formula is the independent reference. */
   unsigned expected=(power*scale+4)>>3;
   assert(recoil_power(power)==expected);count++;
  }
 }
 printf("PASS %u recoil-scale comparisons across all byte powers and waves; original rounding retained\n",count);
 return 0;
}
