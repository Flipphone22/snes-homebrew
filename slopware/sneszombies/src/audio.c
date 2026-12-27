/* IPL upload follows the MIT SNES Diggy Game transport. */
#include "snes.h"
#include "audio.h"
static uint8_t token,ready;
static uint8_t wait(uint8_t p,uint8_t value){uint16_t limit=65535;do{if(REG(0x2140+p)==value)return 1;}while(--limit);return 0;}
static uint8_t upload(uint16_t *src,uint16_t dest,uint16_t n){
 uint16_t size,i;uint8_t t;uint8_t *buffer=oam;
 while(n){size=n>256?256:n;
  REG(0x2181)=(uint16_t)buffer;REG(0x2182)=(uint16_t)buffer>>8;REG(0x2183)=0;
  REG(0x4300)=0;REG(0x4301)=0x80;REG(0x4302)=*src;REG(0x4303)=*src>>8;REG(0x4304)=2;REG(0x4305)=size;REG(0x4306)=size>>8;REG(0x420b)=1;
  REG(0x2142)=dest;REG(0x2143)=dest>>8;t=REG(0x2140)+0x22;if(!t)t=1;REG(0x2141)=t;REG(0x2140)=t;if(!wait(0,t))return 0;
  for(i=0;i<size;i++){REG(0x2141)=buffer[i];REG(0x2140)=i;if(!wait(0,i))return 0;}
  *src+=size;dest+=size;n-=size;
 }return 1;
}
void audio_boot(void){uint16_t src=0x8000;uint8_t t;if(!wait(0,0xaa)||!wait(1,0xbb))return;if(!upload(&src,0x20,0xd0)||!upload(&src,0x200,SPC_SIZE))return;
 REG(0x2142)=(uint8_t)SPC_ENTRY;REG(0x2143)=SPC_ENTRY>>8;REG(0x2141)=0;t=REG(0x2140)+2;if(!t)t=2;REG(0x2140)=t;ready=wait(3,0x42)&&wait(0,0);token=0;
}
void audio_play(uint8_t s){if(!s||!ready||REG(0x2140)!=token)return;REG(0x2141)=s;REG(0x2140)=++token;}
