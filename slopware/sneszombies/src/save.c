#include "game.h"
#include "cold.h"
#include <string.h>
uint8_t save_buffer[32];
#ifdef SNES
void sram_read(void);
void sram_write(void);
_Static_assert(sizeof(Settings)==15,"SRAM schema stores 15 settings bytes");
static COLD uint16_t checksum(void){uint8_t i,a=0,b=0;for(i=0;i<28;i++){a+=save_buffer[i];b+=a;}return a|((uint16_t)b<<8);}
static COLD uint8_t valid_settings(const Settings *p){
 uint8_t i,j;if(p->difficulty>3||p->speed>2||p->devils>1||p->objects>1||p->friendly>1||p->sound>1||p->target>3||p->skin[0]>3||p->skin[1]>3)return 0;
 for(i=0;i<2;i++)for(j=0;j<3;j++)if(p->bindings[i][j]>3)return 0;
 for(i=0;i<2;i++)if(p->bindings[i][0]==p->bindings[i][1]||p->bindings[i][0]==p->bindings[i][2]||p->bindings[i][1]==p->bindings[i][2])return 0;
 return 1;
}
#endif
COLD void save_load_impl(void){
#ifdef SNES
 Settings settings;uint16_t sum;sram_read();sum=save_buffer[28]|((uint16_t)save_buffer[29]<<8);
 if(save_buffer[0]!='B'||save_buffer[1]!='Z'||save_buffer[2]!=3||save_buffer[30]!=0x5a||save_buffer[31]!=0xa5||sum!=checksum()||save_buffer[3]>2||save_buffer[4]>=MAP_COUNT)return;
 memcpy(&settings,save_buffer+5,sizeof(Settings));if(!valid_settings(&settings))return;
 g.settings=settings;g.mode=save_buffer[3];g.map=save_buffer[4];memcpy(&g.highscore,save_buffer+20,4);g.best_combo=save_buffer[24]|((uint16_t)save_buffer[25]<<8);g.best_wave=save_buffer[26];game_load_map();g.save_dirty=0;
#endif
}
COLD void save_flush_impl(void){
#ifdef SNES
 uint16_t sum;memset(save_buffer,0,sizeof(save_buffer));save_buffer[0]='B';save_buffer[1]='Z';save_buffer[2]=3;save_buffer[3]=g.mode;save_buffer[4]=g.map;memcpy(save_buffer+5,&g.settings,sizeof(Settings));memcpy(save_buffer+20,&g.highscore,4);save_buffer[24]=(uint8_t)g.best_combo;save_buffer[25]=g.best_combo>>8;save_buffer[26]=g.best_wave;sum=checksum();save_buffer[28]=(uint8_t)sum;save_buffer[29]=sum>>8;save_buffer[30]=0x5a;save_buffer[31]=0xa5;sram_write();
#endif
}
