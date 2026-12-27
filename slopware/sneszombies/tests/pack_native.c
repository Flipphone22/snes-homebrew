#include <stdio.h>
#include "../src/game.c"
static FILE *out;static uint32_t cases;
static void byte(uint8_t n){fwrite(&n,1,1,out);}
static void word(uint16_t n){fwrite(&n,2,1,out);}
static void state(void){unsigned i;
 fwrite(&g,sizeof(g),1,out);fwrite(pack_hp,sizeof(pack_hp),1,out);fwrite(pack_rail,sizeof(pack_rail),1,out);
 for(i=0;i<BULLETS;i++)word(pack_rail_ready[i]?0:65535);fwrite(pack_stamp,sizeof(pack_stamp),1,out);
 word(round_elapsed);byte(run_round);byte(shake_ticks);byte(devil_source);byte(pack_entities);byte(pack_motion_mask);byte(pack_hit_member);byte(pack_defer_split);byte(pack_cursor);word(population_alive);
 fwrite(crowd_map,sizeof(crowd_map),1,out);
}
static void emit(uint16_t pad){
 uint16_t zero=0;flow_head=flow_tail=pending_count=pending_head=pending_tail=0;memset(flow,255,sizeof(flow));flow_targets[0]=flow_targets[1]=NO_CELL;flow_dirty=1;
 crowd_begin();population_alive=game_population();state();word(pad);word(zero);game_step(pad,0);state();cases++;
}
static void setup(uint8_t mask){unsigned m;
 game_init();game_start();memset(g.e,0,sizeof(g.e));memset(g.b,0,sizeof(g.b));memset(g.cells,0,sizeof(g.cells));memset(g.health,0,sizeof(g.health));memset(g.fx,0,sizeof(g.fx));
 memset(pack_hp,0,sizeof(pack_hp));memset(pack_rail,0,sizeof(pack_rail));memset(pack_rail_ready,0,sizeof(pack_rail_ready));memset(pack_stamp,0,sizeof(pack_stamp));
 g.scene=PLAY;g.mode=SOLO;g.wave=20;run_round=20;g.tick=3;g.intermission=250;g.remaining=1;g.seed=123;g.p[0].x=440;g.p[0].y=300;g.p[0].hp=100;g.p[0].inv=255;g.p[1].hp=0;
 crowd_stale=1;pack_entities=mask?1:0;pack_motion_mask=pack_defer_split=pack_cursor=0;pack_hit_member=255;
 g.e[0]=(Enemy){128,128,200,mask<<4,45,0,0,0,0};for(m=0;m<4;m++)pack_hp[0][m]=(mask&(1<<m))?200:0;
 /* Keep injured formations intact during shape/collision tests. */
 g.b[23]=(Bullet){420,360,0,0,255,RAIL,0,0,0};
}
int main(int argc,char **argv){unsigned x,y,m,k,i,j;uint32_t zero=0;if(argc!=2||!(out=fopen(argv[1],"wb")))return 1;fwrite(&zero,4,1,out);
 for(y=0;y<16;y++)for(x=0;x<16;x++){setup(15);g.e[0].x+=x;g.e[0].y+=y;if((x+y)&1)g.cells[9*32+9]=STONE;emit(0);}
 for(m=1;m<15;m++)for(k=0;k<8;k++){setup(m);g.e[0].x+=k;g.e[0].y+=15-k;g.e[1]=(Enemy){152,152,200,0,0,0,0,255,0};emit(0);}
 for(k=0;k<16;k++){setup(15);g.e[0].stun=30;g.e[0].kx=k&1?6:-6;g.e[0].ky=k&2?6:-6;if(k&4)g.cells[8*32+9]=STONE;if(k&8)g.e[1]=(Enemy){160,128,200,0,0,0,0,255,0};emit(0);}
 for(m=0;m<4;m++)for(k=0;k<4;k++){setup(15);g.p[0].x=128+pack_dx[m];g.p[0].y=128+pack_dy[m];g.p[0].inv=0;g.wave=1+k*20;emit(0);}
 for(m=0;m<4;m++)for(k=0;k<4;k++){setup(15);g.e[0].stun=255;g.b[0]=(Bullet){128+pack_dx[m]-4,128+pack_dy[m],4,0,30,k==0?PISTOL:k==1?UZI:k==2?SHOTGUN:RAIL,0,0,3};emit(0);}
 setup(15);g.e[0].stun=255;g.b[0]=(Bullet){116,120,4,0,30,RAIL,0,0,3};for(i=0;i<8;i++)emit(0);
 for(m=0;m<4;m++){setup(15);g.e[0].stun=255;pack_hp[0][m]=1;g.b[0]=(Bullet){128+pack_dx[m]-4,128+pack_dy[m],4,0,30,PISTOL,0,0,3};g.b[23].life=0;emit(0);}
 for(k=0;k<4;k++){setup(15);g.e[0].stun=255;for(m=0;m<4;m++)pack_hp[0][m]=k&1?5:20;g.b[0]=(Bullet){128,128,0,0,1,ROCKET,0,0,10};if(k&2)g.flags[ROCKET]=F_CLUSTER;g.b[23].life=0;emit(0);}
 setup(15);g.e[0].stun=255;g.e[1]=(Enemy){88,120,20,1,255,0,0,255,0};g.b[0]=(Bullet){116,120,4,0,30,WEAPONS,2,3,2};g.rail_hits[0][0]=1;for(i=0;i<6;i++)emit(0);
 setup(15);g.e[0].x=16;g.e[0].y=192;g.e[0].cool=0;g.p[0].x=480;g.p[0].y=192;g.cells[11*32+2]=WALL;g.health[11*32+2]=16;for(i=0;i<24;i++)emit(0);
 /* Actual 384-body updates exercise weighted counts and crowded motion. */
 setup(0);g.b[23].life=0;memset(g.e,0,sizeof(g.e));pack_entities=96;g.wave=80;run_round=80;
 for(i=0;i<96;i++){g.e[i]=(Enemy){32+(i%10)*32,32+(i/10)*32,200,240,0,0,0,0,0};for(j=0;j<4;j++)pack_hp[i][j]=200;}
 for(i=0;i<64;i++){g.p[0].inv=255;emit(0);if(game_population()!=384)return 2;}
 /* Late reserve refill and successive packed spawns through the real scheduler. */
 setup(0);memset(g.e,0,sizeof(g.e));memset(g.b,0,sizeof(g.b));
 g.wave=50;run_round=50;g.intermission=0;g.remaining=0;g.spawn_timer=0;round_elapsed=0;
 for(i=0;i<40;i++){g.p[0].inv=255;emit(0);}
 /* A wounded pack keeps its identity when dissolving it would exhaust slots. */
 setup(15);g.b[23].life=0;
 for(i=1;i<49;i++)g.e[i]=(Enemy){16+((i-1)%12)*32,240+((i-1)/12)*32,20,0,45,0,0,255,0};
 pack_hp[0][0]=1;g.e[0].stun=255;g.b[0]=(Bullet){116,120,4,0,30,PISTOL,0,0,3};emit(0);
 fseek(out,0,SEEK_SET);fwrite(&cases,4,1,out);fclose(out);printf("Generated %u packed full-update fixtures\n",(unsigned)cases);return 0;
}
