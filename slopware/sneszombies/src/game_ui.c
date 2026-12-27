#include "game.h"
#include "cold.h"
#include "../assets/maps.h"
#ifdef SNES
#include "snes.h"
#endif
#include <string.h>
#include "../assets/progression.h"

const Settings default_settings={0,1,1,1,1,1,2,{0,1},{{0,1,2},{0,1,2}}};
const uint16_t face_buttons[4]={Y,B,A,X};
const uint8_t match_targets[4]={1,3,5,10};
const char *const character_names[4]={"BLUE","ORANGE","GREEN","PURPLE"};
const uint8_t character_palettes[4]={0,1,6,7};
const char *const map_names[MAP_COUNT]={"BIG ONE","BOXY","BUTTONS","MAZE","GLADIATOR","STRIP","TIGHT","COLUMNS","CASTLE","BIG BOXY","RECTY","PATCHY","FOREST BOX","TIGHT TWO","MASSIVE","THIN LINE","FOUR CASTLES","THE STRIPS"};
static const uint16_t capacities[WEAPONS]={0,100,20,10,20,5,10,20,10,15};
static const uint8_t delays[WEAPONS]={10,5,14,8,14,8,8,14,8,6};
const uint8_t unlock_at[WEAPONS]={0,5,10,15,20,30,40,50,55,70};

uint16_t game_capacity(uint8_t w){uint16_t n=capacities[w];return g.flags[w]&F_QUAD_AMMO?n*4:g.flags[w]&F_DOUBLE_AMMO?n*2:n;}
uint8_t game_fire_delay(uint8_t w){uint8_t n=delays[w];if(w==ROCKET)return g.flags[w]&F_RAPID?8:g.flags[w]&F_FAST?10:n;if(g.flags[w]&F_RAPID)n/=4;else if(g.flags[w]&F_FAST)n/=2;return n<2?2:n;}
uint8_t game_combo_duration(uint16_t multiplier){if(!multiplier)multiplier=1;return combo_times[multiplier>100?99:multiplier-1];}
const char *game_upgrade_name(uint8_t index){
 if(index>=UPGRADE_COUNT)return "ALL UPGRADES";
 switch(upgrade_rules[index].flag){
 case F_UNLOCK:return "NEW WEAPON";case F_FAST:return "FAST FIRE";case F_RAPID:return "RAPID FIRE";
 case F_DOUBLE_DAMAGE:return "DOUBLE DAMAGE";case F_QUAD_DAMAGE:return "QUAD DAMAGE";
 case F_DOUBLE_AMMO:return "DOUBLE AMMO";case F_QUAD_AMMO:return "QUAD AMMO";
 case F_LONG:return "LONG SHOT";case F_INFINITE:return "INFINITE RANGE";
 case F_WIDE:return "WIDE SHOT";case F_WIDER:return "WIDER SHOT";
 case F_BIG:return "BIG BANG";case F_BIGGER:return "BIGGER BANG";default:return "CLUSTER BURST";
 }
}
COLD void progression_impl(void){
 uint8_t w,i;uint16_t flag;
 g.combo=overlay_arg>999?999:overlay_arg;if(g.combo<1)g.combo=1;if(g.combo>g.peak)g.peak=g.combo;
 while(g.upgrade_cursor<UPGRADE_COUNT&&upgrade_rules[g.upgrade_cursor].multiplier<=g.peak){
  i=g.upgrade_cursor++;w=upgrade_rules[i].weapon;flag=upgrade_rules[i].flag;g.flags[w]|=flag;
  if(flag==F_UNLOCK&&w>g.unlocked)g.unlocked=w;
  if(flag&(F_UNLOCK|F_DOUBLE_AMMO|F_QUAD_AMMO)){g.p[0].ammo[w]=game_capacity(w);g.p[1].ammo[w]=game_capacity(w);}
  g.last_upgrade=i;g.notice_type=1;g.notice_timer=100;g.sound=4;
 }
 g.combo_time=game_combo_duration(g.combo);
}
COLD void load_map_impl(void){
 uint16_t i;
#ifdef SNES
 uint16_t source=MAP_ROM_OFFSET+(uint16_t)g.map*CELLS,dest=(uint16_t)g.cells;
 REG(0x2181)=(uint8_t)dest;REG(0x2182)=dest>>8;REG(0x2183)=0;
 REG(0x4300)=0;REG(0x4301)=0x80;REG(0x4302)=(uint8_t)source;REG(0x4303)=source>>8;REG(0x4304)=3;REG(0x4305)=(uint8_t)CELLS;REG(0x4306)=CELLS>>8;REG(0x420b)=1;
#else
 memcpy(g.cells,map_data[g.map],CELLS);
#endif
 for(i=0;i<CELLS;i++)g.health[i]=g.cells[i]==STONE?127:g.cells[i]==BARREL?2:g.cells[i]==WALL?16:0;
 g.dirty=1;
}
static COLD void open_menu(uint8_t scene,uint8_t parent){g.return_scene=parent;g.scene=scene;g.menu=0;g.list_scroll=0;g.dirty=1;}
static COLD void back_menu(void){g.scene=g.return_scene;g.menu=0;g.dirty=1;}
static COLD void option_change(uint8_t row,uint8_t reverse){
 uint8_t *p=0,n=2;
 switch(row){case 0:p=&g.settings.difficulty;n=4;break;case 1:p=&g.settings.speed;n=3;break;case 2:p=&g.settings.devils;break;case 3:p=&g.settings.objects;break;case 4:p=&g.settings.friendly;break;case 5:p=&g.settings.sound;break;}
 if(p){*p=(*p+(reverse?n-1:1))%n;g.save_dirty=1;}
 else if(row==6){g.settings.difficulty=0;g.settings.speed=1;g.settings.devils=g.settings.objects=g.settings.friendly=g.settings.sound=1;g.settings.target=2;g.save_dirty=1;}
}
COLD void menu_input_impl(void){
 uint16_t pad=menu_pad[0]|menu_pad[1];uint8_t count,row,i,old,value;
 if(g.scene==TITLE){
  if(pad&UP)g.menu=g.menu?g.menu-1:6;if(pad&DOWN)g.menu=(g.menu+1)%7;
  if(pad&(LEFT|RIGHT)){
   if(g.menu==0)g.mode=(g.mode+1)%2;
   else if(g.menu==1){g.map=(g.map+(pad&LEFT?MAP_COUNT-1:1))%MAP_COUNT;game_load_map();}
   else if(g.menu==2||g.menu==3){i=g.menu-2;g.settings.skin[i]=(g.settings.skin[i]+(pad&LEFT?3:1))&3;}
   g.save_dirty=1;
  }
  if(pad&SELECT){open_menu(UPGRADE_LIST,TITLE);return;}
  if(pad&START){game_start();return;}
  if(pad&A){switch(g.menu){case 1:open_menu(ROOMS,TITLE);break;case 4:open_menu(OPTIONS,TITLE);break;case 5:open_menu(CONTROLS,TITLE);break;case 6:game_start();break;}}
  return;
 }
 if(g.scene==PAUSE){
  if(pad&(START|B)){g.scene=PLAY;g.dirty=1;return;}
  if(pad&SELECT){game_record();g.scene=TITLE;g.dirty=1;return;}
  if(pad&UP)g.menu=g.menu?g.menu-1:4;if(pad&DOWN)g.menu=(g.menu+1)%5;
  if(pad&A){switch(g.menu){case 0:g.scene=PLAY;g.dirty=1;break;case 1:open_menu(UPGRADE_LIST,PAUSE);break;case 2:open_menu(OPTIONS,PAUSE);break;case 3:open_menu(CONTROLS,PAUSE);break;case 4:game_record();g.scene=TITLE;g.dirty=1;break;}}
  return;
 }
 if(pad&(B|START)){back_menu();return;}
 if(g.scene==ROOMS){
  if(pad&UP)g.map=g.map?g.map-1:MAP_COUNT-1;if(pad&DOWN)g.map=(g.map+1)%MAP_COUNT;
  if(pad&LEFT)g.map=(g.map+MAP_COUNT-6)%MAP_COUNT;if(pad&RIGHT)g.map=(g.map+6)%MAP_COUNT;
  if(pad&(UP|DOWN|LEFT|RIGHT)){game_load_map();g.save_dirty=1;}if(pad&A)back_menu();return;
 }
 if(g.scene==UPGRADE_LIST){if(pad&UP){if(g.list_scroll)g.list_scroll--;}if(pad&DOWN){if(g.list_scroll<UPGRADE_COUNT-7)g.list_scroll++;}if(pad&LEFT)g.list_scroll=g.list_scroll>7?g.list_scroll-7:0;if(pad&RIGHT)g.list_scroll=g.list_scroll+7>UPGRADE_COUNT-7?UPGRADE_COUNT-7:g.list_scroll+7;return;}
 count=g.scene==OPTIONS?7:5;if(pad&UP)g.menu=g.menu?g.menu-1:count-1;if(pad&DOWN)g.menu=(g.menu+1)%count;
 if(!(pad&(LEFT|RIGHT|A)))return;
 if(g.scene==OPTIONS){option_change(g.menu,(pad&LEFT)!=0);return;}
 if(!g.menu){g.control_player^=1;return;}
 if(g.menu==4){for(i=0;i<3;i++)g.settings.bindings[g.control_player][i]=i;g.save_dirty=1;return;}
 row=g.menu-1;old=g.settings.bindings[g.control_player][row];value=(old+(pad&LEFT?3:1))&3;
 for(i=0;i<3;i++)if(g.settings.bindings[g.control_player][i]==value)g.settings.bindings[g.control_player][i]=old;
 g.settings.bindings[g.control_player][row]=value;g.save_dirty=1;
}

#ifdef SNES
static COLD void marker(uint8_t row,uint8_t y){ui_text(3,y,g.menu==row?">":" ",5);}
static COLD void minimap(void){
 uint8_t x,y,q,xx,yy,mask,stone;
 for(y=0;y<6;y++)for(x=0;x<8;x++){
  mask=0;for(q=0;q<4;q++){stone=0;for(yy=0;yy<2;yy++)for(xx=0;xx<2;xx++)if(g.cells[(y*4+(q>>1)*2+yy)*32+x*4+(q&1)*2+xx]==STONE)stone=1;if(stone)mask|=1<<q;}
  wram_at(0x1000+(11+y)*64+(22+x)*2);wram_word((232+mask)|(6<<10)|0x2000);
 }
}
COLD void menu_draw_impl(void){
 static const char *const modes[2]={"SOLO","CO-OP"};
 static const char *const difficulties[4]={"BEGINNER","INTERMEDIATE","EXPERT","NIGHTMARE"};
 static const char *const speeds[3]={"SLOW","NORMAL","FAST"};
 static const char *const option_names[7]={"DIFFICULTY","SPEED","DEVILS","OBJECT COLLISION","FRIENDLY FIRE","SOUND","RESET OPTIONS"};
 static const char *const face_names[4]={"Y","B","A","X"};
 static const char *const pause_names[5]={"RESUME","UPGRADE CHART","OPTIONS","CONTROLS","QUIT TO TITLE"};
 uint8_t i,row,index,first;const char *value;
 if(g.scene==TITLE){
  ui_panel(2,2,28,23);ui_large(12,3,"SNES",6);ui_large(9,5,"ZOMBIES",5);
  for(i=0;i<7;i++)marker(i,9+i*2);
  ui_text(5,9,"MODE",4);ui_text(17,9,modes[g.mode==COOP],6);ui_text(5,11,"ROOM",4);ui_text(13,11,map_names[g.map],6);
  ui_text(5,13,"PLAYER 1",4);ui_text(18,13,character_names[g.settings.skin[0]],6);ui_text(5,15,"PLAYER 2",4);ui_text(18,15,character_names[g.settings.skin[1]],5);
  ui_text(5,17,"OPTIONS",4);ui_text(5,19,"CONTROLS",4);ui_text(5,21,"START GAME",5);ui_text(3,23,"FIGHT THE ARMY OF THE DEAD",6);
  ui_text(2,26,"START: PLAY  A: OPEN  LR: SET",4);ui_text(1,27,"BEST",4);ui_score(6,27,g.highscore);ui_text(15,27,"SELECT: UPGRADES",6);return;
 }
 if(g.scene==PAUSE){ui_panel(3,5,26,18);ui_large(10,6,"PAUSE",5);for(i=0;i<5;i++){marker(i,10+i*2);ui_text(5,10+i*2,pause_names[i],g.menu==i?5:4);}ui_text(4,21,"START: RESUME  A: OPEN",6);return;}
 ui_panel(1,3,30,22);
 if(g.scene==ROOMS){
  ui_large(9,4,"ROOMS",5);first=g.map/6*6;
  for(i=0;i<6&&first+i<MAP_COUNT;i++){index=first+i;row=9+i*2;ui_text(2,row,index==g.map?">":" ",5);ui_number(4,row,index+1,2,5);ui_text(7,row,map_names[index],index==g.map?6:4);}
  minimap();ui_text(3,22,"UP/DOWN: ROOM  LR: PAGE",4);ui_text(3,24,"A/B/START: BACK",6);return;
 }
 if(g.scene==UPGRADE_LIST){
  ui_large(8,4,"UPGRADES",5);
  for(i=0;i<7;i++){index=g.list_scroll+i;row=8+i*2;ui_number(2,row,upgrade_rules[index].multiplier,3,g.peak>=upgrade_rules[index].multiplier?6:5);ui_text(6,row,weapon_names[upgrade_rules[index].weapon],4);ui_text(15,row,game_upgrade_name(index),g.peak>=upgrade_rules[index].multiplier?6:5);}
  ui_text(2,24,"UP/DOWN: SCROLL  B: BACK",6);return;
 }
 if(g.scene==OPTIONS){
  ui_large(9,4,"OPTIONS",5);
  for(i=0;i<7;i++){row=8+i*2;marker(i,row);ui_text(5,row,option_names[i],4);value=0;
   if(i==0)value=difficulties[g.settings.difficulty];else if(i==1)value=speeds[g.settings.speed];else if(i>=2&&i<=5){uint8_t on=i==2?g.settings.devils:i==3?g.settings.objects:i==4?g.settings.friendly:g.settings.sound;value=on?"ON":"OFF";}
   if(value)ui_text(i==0?17:25,row,value,6);
  }ui_text(2,24,"LR: CHANGE  B/START: BACK",6);return;
 }
 ui_large(8,4,"CONTROLS",5);ui_text(5,8,"PLAYER",4);ui_number(25,8,g.control_player+1,1,6);marker(0,8);
 for(i=0;i<3;i++){row=11+i*3;marker(i+1,row);ui_text(5,row,i==0?"FIRE":i==1?"AIM LOCK":"REVIVE",4);ui_text(25,row,face_names[g.settings.bindings[g.control_player][i]],6);}
 marker(4,20);ui_text(5,20,"RESET BINDINGS",4);ui_text(3,22,"R/L: NEXT/PREVIOUS WEAPON",4);ui_text(3,24,"LR: CHANGE  B/START: BACK",6);
}
#else
COLD void menu_draw_impl(void){}
#endif
