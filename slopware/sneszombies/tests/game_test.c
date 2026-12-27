#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
static void start(uint8_t mode,uint8_t map){game_init();g.mode=mode;g.map=map;game_start();}
static void ticks(int n,uint16_t a,uint16_t b){while(n--)game_step(a,b);}
static void press(uint16_t pad){ticks(1,pad,0);ticks(1,0,0);}
extern uint8_t crowd_stale;
static void empty_room(void){crowd_stale=1;memset(g.cells,0,sizeof(g.cells));memset(g.e,0,sizeof(g.e));g.intermission=250;g.remaining=1;g.p[0].x=88;g.p[0].y=120;g.p[1].x=168;g.p[1].y=152;game_camera();}
static int walls(void){int n=0;for(int i=0;i<CELLS;i++)n+=g.cells[i]==WALL;return n;}
static void offsets(const char *path){
 FILE *f=fopen(path,"w");assert(f);fprintf(f,"return {size=%zu,player_size=%zu,enemy_size=%zu,bullet_size=%zu,fx_size=%zu,cells_count=%d,enemies=%d,bullets=%d,fx_count=%d,rail_id=%d,charges_id=%d,map_count=%d",sizeof(g),sizeof(Player),sizeof(Enemy),sizeof(Bullet),sizeof(Effect),CELLS,ENEMIES,BULLETS,FX,RAIL,CHARGES,MAP_COUNT);
#define G(name) fprintf(f,",%s=%zu",#name,offsetof(Game,name))
 G(score);G(tick);G(kills);G(combo);G(peak);G(combo_time);G(scene);G(mode);G(map);G(menu);G(wave);G(remaining);G(intermission);G(unlocked);G(dirty);G(camera_x);G(camera_y);G(cells);G(health);G(blood);G(blood_more);G(p);G(e);G(b);G(fx);
 G(settings);G(flags);G(upgrade_cursor);G(notice_timer);G(notice_type);G(multikill);G(highscore);G(best_combo);G(best_wave);G(save_dirty);G(return_scene);G(list_scroll);
#undef G
#define P(name) fprintf(f,",p_%s=%zu",#name,offsetof(Player,name))
 P(x);P(y);P(dir);P(hp);P(weapon);P(cool);P(inv);P(revive);P(frags);P(ammo);
#undef P
#define E(name) fprintf(f,",e_%s=%zu",#name,offsetof(Enemy,name))
 E(x);E(y);E(hp);E(type);E(cool);E(kx);E(ky);E(stun);E(flash);
#undef E
#define S(name) fprintf(f,",s_%s=%zu",#name,offsetof(Settings,name))
 S(difficulty);S(speed);S(devils);S(objects);S(friendly);S(sound);S(target);S(skin);S(bindings);
#undef S
 fprintf(f,"}\n");fclose(f);
}
static void check_map(void){
 uint16_t queue[CELLS];uint8_t seen[CELLS]={0};int h=0,t=0,count=0;uint16_t c=game_cell(g.p[0].x,g.p[0].y);queue[t++]=c;seen[c]=1;
 while(h<t){c=queue[h++];count++;for(int d=0;d<4;d++){int n=c+(d==0?-32:d==1?32:d==2?-1:1);if(n<0||n>=CELLS||(d==2&&c%32==0)||(d==3&&c%32==31))continue;if(!seen[n]&&g.cells[n]!=STONE){seen[n]=1;queue[t++]=n;}}}
 int expected=0;for(int j=0;j<CELLS;j++)expected+=g.cells[j]!=STONE;assert(count==expected);assert(g.cells[15]==FLOOR&&g.cells[23*32+16]==FLOOR);assert(g.cells[game_cell(g.p[0].x,g.p[0].y)]!=STONE);
}
extern uint8_t flow[CELLS];
int main(int argc,char **argv){
 if(argc>1)offsets(argv[1]);
 for(int map=0;map<MAP_COUNT;map++){start(COOP,map);check_map();assert(g.p[1].hp==100);uint16_t x=g.p[1].x;ticks(10,RIGHT,LEFT);assert(g.p[1].x<x);}
 start(SOLO,0);empty_room();int x=g.p[0].x;ticks(5,RIGHT,0);assert(g.p[0].x==x+10);ticks(100,LEFT,0);assert(g.p[0].x>=4);
 start(SOLO,0);empty_room();g.p[0].x=280;g.p[0].y=200;game_camera();assert(g.camera_x==152&&g.camera_y==112);ticks(60,RIGHT|DOWN,0);assert(g.p[0].x>255&&g.camera_x>152&&g.camera_y>112);g.p[0].x=500;g.p[0].y=375;game_camera();assert(g.camera_x==256&&g.camera_y==208);
 start(COOP,0);empty_room();g.p[0].x=256;g.p[0].y=192;g.p[1].x=280;g.p[1].y=192;ticks(120,LEFT,RIGHT);assert(g.p[1].x-g.p[0].x<=208);assert((int)g.p[0].x-g.camera_x>=16&&(int)g.p[1].x-g.camera_x<=240);
 start(SOLO,0);empty_room();ticks(1,START,0);assert(g.scene==PAUSE);x=g.p[0].x;ticks(10,RIGHT,0);assert(g.p[0].x==x);ticks(1,START,0);assert(g.scene==PLAY);
 start(SOLO,0);empty_room();g.unlocked=RAIL;g.p[0].weapon=WALLS;g.p[0].ammo[WALLS]=2;g.p[0].dir=2;ticks(1,Y,0);assert(walls()==1&&g.p[0].ammo[WALLS]==1);ticks(14,Y,0);assert(walls()==1);
 start(SOLO,0);empty_room();uint16_t c=game_cell(88,120);g.cells[c]=BARREL;g.health[c]=2;g.cells[c+2]=BARREL;g.health[c+2]=2;game_blast(88,120,0);ticks(3,0,0);assert(g.cells[c]==FLOOR&&g.cells[c+2]==FLOOR);
 start(SOLO,0);empty_room();for(int k=0;k<69;k++){g.e[0].x=180;g.e[0].y=120;g.e[0].hp=1;game_blast(180,120,0);}assert(g.combo==70&&g.peak==70&&g.unlocked==RAIL);g.intermission=0;g.spawn_timer=255;ticks(180,0,0);assert(g.combo<70&&g.unlocked==RAIL&&g.peak==70);
 start(SOLO,0);empty_room();g.p[0].x=152;g.e[0].x=88;g.e[0].y=120;g.e[0].hp=20;g.cells[game_cell(104,120)]=WALL;g.health[game_cell(104,120)]=16;ticks(16,0,0);assert(g.health[game_cell(104,120)]==15);
 start(SOLO,0);empty_room();g.e[0].x=110;g.e[0].y=120;g.e[0].hp=10;g.p[0].dir=2;ticks(6,Y,0);assert(g.e[0].hp==9&&g.e[0].x>110);int blood=0;for(int j=0;j<CELLS/8;j++)blood|=g.blood[j];assert(blood);int particles=0;for(int j=0;j<FX;j++)particles+=g.fx[j].kind&&g.fx[j].life;assert(particles);
 start(SOLO,0);empty_room();g.e[0].x=104;g.e[0].y=120;g.e[0].hp=20;g.cells[game_cell(112,120)]=STONE;game_hit_enemy(0,1,0,1,0,5);ticks(6,0,0);assert(g.e[0].x<=107);assert(g.e[0].hp==19);
 start(COOP,0);empty_room();g.p[1].hp=0;g.p[1].x=96;g.p[1].y=120;ticks(60,A,0);assert(g.p[1].hp==50);
 start(SOLO,0);empty_room();g.p[0].dir=0;ticks(1,B|RIGHT,0);assert(g.p[0].dir==0);g.p[0].hp=30;g.cells[game_cell(g.p[0].x,g.p[0].y)]=MEDKIT;ticks(1,0,0);assert(g.p[0].hp==100);g.unlocked=UZI;g.p[0].ammo[UZI]=1;g.cells[game_cell(g.p[0].x,g.p[0].y)]=AMMO;ticks(1,0,0);assert(g.p[0].ammo[UZI]==100);
 start(SOLO,0);g.p[0].hp=0;ticks(1,0,0);assert(g.scene==OVER);ticks(1,START,0);assert(g.scene==TITLE);
 start(SOLO,0);ticks(100,0,0);assert(g.wave==1);int n=0;for(int k=0;k<ENEMIES;k++)n+=g.e[k].hp!=0;assert(n>0);
 start(SOLO,0);empty_room();g.e[0].x=200;g.e[0].y=200;g.e[0].hp=250;uint16_t blood_cell=game_cell(200,200);for(int level=1;level<=4;level++){game_hit_enemy(0,1,0,0,0,0);assert(game_blood_level(blood_cell)==level);}game_hit_enemy(0,1,0,0,0,0);assert(game_blood_level(blood_cell)==4);game_start();assert(game_blood_level(blood_cell)==0);
 start(SOLO,0);ticks(15,0,0);int opening=0;for(int i=0;i<ENEMIES;i++)opening+=g.e[i].hp!=0;assert(g.wave==1&&opening==4&&g.remaining==8);g.p[0].inv=255;ticks(90,0,0);int density=0;for(int i=0;i<ENEMIES;i++)density+=g.e[i].hp!=0;assert(density==8&&g.remaining==4);for(int i=1;i<ENEMIES;i++)g.e[i].hp=0;g.remaining=0;ticks(1,0,0);assert(g.wave==1);round_elapsed=600;g.e[0].hp=0;crowd_stale=1;ticks(31,0,0);assert(g.wave==2&&g.remaining>0);start(COOP,0);ticks(15,0,0);assert(g.wave==1&&g.remaining==12&&game_wave_cap(1)==12);
 for(int weapon=0;weapon<WEAPONS;weapon++){
  start(SOLO,0);empty_room();g.unlocked=RAIL;g.p[0].dir=2;g.p[0].weapon=weapon;g.p[0].ammo[weapon]=10;
  if(weapon==GRENADE){ticks(12,Y,0);assert(g.p[0].ammo[weapon]==10);ticks(1,0,0);}else ticks(1,Y,0);
  if(weapon)assert(g.p[0].ammo[weapon]==9);
  if(weapon==BARRELS||weapon==WALLS||weapon==MINES||weapon==CHARGES)assert(g.cells[game_cell(104,120)]==(weapon==BARRELS?BARREL:weapon==WALLS?WALL:weapon==CHARGES?CHARGE:MINE));else{int count=0;for(int k=0;k<BULLETS;k++)count+=g.b[k].life!=0;assert(count==(weapon==SHOTGUN?3:1));}
  if(weapon==GRENADE){ticks(20,0,0);assert(g.b[0].life);ticks(28,0,0);int effects=0;for(int k=0;k<FX;k++)effects+=g.fx[k].life!=0;assert(effects>0);}
  if(weapon==MINES){g.e[0].x=104;g.e[0].y=120;g.e[0].hp=1;crowd_stale=1;ticks(4,0,0);assert(g.cells[game_cell(104,120)]==MINE&&g.kills==0);g.p[0].cool=0;ticks(1,Y,0);assert(g.cells[game_cell(104,120)]==FLOOR&&g.kills==1);}
 }

 start(SOLO,0);empty_room();for(int i=0;i<UPGRADE_COUNT;i++){game_progression(upgrade_rules[i].multiplier);assert(g.flags[upgrade_rules[i].weapon]&upgrade_rules[i].flag);}assert(g.upgrade_cursor==58&&g.peak==125&&g.unlocked==RAIL);assert(game_capacity(UZI)==400&&game_capacity(WALLS)==20&&game_fire_delay(UZI)==2);assert(game_combo_duration(125)<game_combo_duration(5));
 for(int difficulty=0;difficulty<4;difficulty++){game_init();g.settings.difficulty=difficulty;g.settings.skin[0]=2;game_start();const int waves[4]={0,9,19,34},multipliers[4]={1,10,30,50};assert(g.wave==waves[difficulty]&&g.combo==multipliers[difficulty]&&g.settings.skin[0]==2);}
 start(SOLO,0);empty_room();g.unlocked=CHARGES;g.p[0].weapon=CHARGES;g.p[0].ammo[CHARGES]=1;g.p[0].dir=2;press(Y);assert(g.cells[game_cell(104,120)]==CHARGE&&g.p[0].ammo[CHARGES]==0);ticks(8,0,0);press(Y);assert(g.cells[game_cell(104,120)]==FLOOR&&g.p[0].weapon==CHARGES);
 start(COOP,0);empty_room();for(int i=0;i<2;i++){g.p[i].weapon=CHARGES;g.p[i].ammo[CHARGES]=1;}g.p[0].dir=2;g.p[1].dir=6;ticks(1,Y,Y);ticks(10,0,0);press(Y);assert(g.cells[game_cell(104,120)]==FLOOR&&g.cells[game_cell(152,152)]==CHARGE);

 start(SOLO,0);empty_room();g.e[0].x=300;g.e[0].y=300;g.e[0].hp=250;g.e[0].stun=250;ticks(80,0,0);uint16_t nav_cell=game_cell(104,120);assert(flow[nav_cell]!=255);g.unlocked=BARRELS;g.p[0].weapon=BARRELS;g.p[0].ammo[BARRELS]=1;g.p[0].dir=2;press(Y);ticks(80,0,0);assert(flow[nav_cell]!=255);game_blast(104,120,0);ticks(80,0,0);assert(flow[nav_cell]!=255);
 for(int friendly=0;friendly<2;friendly++){start(COOP,0);empty_room();g.settings.friendly=friendly;g.p[1].x=125;g.p[1].y=120;g.p[1].inv=0;g.p[0].dir=2;ticks(6,Y,0);assert(g.p[1].hp==(friendly?88:100));}
 for(int objects=0;objects<2;objects++){start(SOLO,0);empty_room();g.settings.objects=objects;g.cells[game_cell(104,120)]=WALL;ticks(10,RIGHT,0);assert(objects?g.p[0].x<=91:g.p[0].x>100);}
 start(SOLO,0);empty_room();g.p[0].x=100;g.p[0].y=100;ticks(50,RIGHT|DOWN,0);assert(g.p[0].x==170&&g.p[0].y==170);
 start(SOLO,0);empty_room();g.unlocked=RAIL;g.p[0].weapon=RAIL;g.p[0].ammo[RAIL]=10;g.p[0].dir=2;g.e[0].x=120;g.e[0].y=120;g.e[0].hp=20;ticks(1,Y,0);ticks(12,0,0);assert(g.e[0].hp==16);
 start(SOLO,0);empty_room();g.unlocked=UZI;g.p[0].weapon=UZI;g.p[0].ammo[UZI]=0;press(Y);assert(g.p[0].weapon==PISTOL&&g.notice_type==2);
 start(SOLO,0);empty_room();g.score=12345;g.peak=71;g.wave=4;g.p[0].hp=0;ticks(1,0,0);assert(g.highscore==12345&&g.best_combo==71&&g.best_wave==4);game_start();assert(g.highscore==12345);
 game_init();g.menu=4;press(A);assert(g.scene==OPTIONS);press(RIGHT);assert(g.settings.difficulty==1);press(START);assert(g.scene==TITLE);g.menu=5;press(A);press(DOWN);press(RIGHT);assert(g.settings.bindings[0][0]==1&&g.settings.bindings[0][1]==0);press(B);press(START);assert(g.scene==PLAY);empty_room();int bullets=0;press(B);for(int i=0;i<BULLETS;i++)bullets+=g.b[i].life!=0;assert(bullets>0);
 for(int m=0;m<MAP_COUNT;m++){start(COOP,m);for(int k=0;k<4000;k++){uint16_t pad=Y|((k/40)%4==0?RIGHT:(k/40)%4==1?DOWN:(k/40)%4==2?LEFT:UP);game_step(pad,pad^RIGHT);assert(g.p[0].x>=4&&g.p[0].x<WORLD_W-4&&g.p[0].y>=3&&g.p[0].y<WORLD_H-3);assert(g.camera_x<=256&&g.camera_y<=208);assert(g.scene<=OVER&&g.unlocked<WEAPONS&&g.combo>=1&&g.combo<=999);for(int j=0;j<CELLS;j++)assert(g.cells[j]<=CHARGE);if(g.scene==OVER)game_start();}}
 puts("PASS 18 connected rooms, all 58 original milestones, 10 weapons, charge ownership/detonation, charged grenades, upgrades, settings, custom controls, normalized diagonal movement, friendly fire, object collision, rail single-hit piercing, records, camera, blood/knockback, and 72000 simulation ticks");return 0;
}
