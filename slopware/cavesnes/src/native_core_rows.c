#include "native_core_data.h"
#include <string.h>

uint16_t cs_core_map_row(uint32_t index) {
 uint16_t group=cs_core_map_groups[(uint16_t)(index>>2)];
 return cs_core_map_words[(uint16_t)(group<<2)|((uint8_t)index&3)];
}

void cs_core_decode_row(uint16_t row,uint16_t *out) {
 uint32_t offset=cs_core_row_offsets[row]|((uint32_t)cs_core_row_banks[row]<<16);
 const uint8_t *p=cs_core_row_data+offset;
 uint8_t tag=*p++,i,bits,left=8;
 const uint8_t *mask;
 if(tag==255) {memcpy(out,p,40);return;}
 memcpy(out,cs_core_row_templates+(uint16_t)tag*20,40);
 mask=p;p+=3;bits=*mask++;
 for(i=0;i<20;i++) {
  if(bits&1) {out[i]=(uint16_t)p[0]|((uint16_t)p[1]<<8);p+=2;}
  bits>>=1;
  if(!--left && i!=19) {bits=*mask++;left=8;}
 }
}
