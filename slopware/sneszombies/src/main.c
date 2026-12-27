#include "game.h"
#include "snes.h"
#include "cold.h"
/* Simulation time follows the hardware clock. Late rendering can require an
   extra complete update; it must not permanently slow movement and timers. */
uint16_t presented_frames,simulation_updates,simulation_catchups,simulation_resyncs;
static uint16_t clock_now(void){
 volatile uint8_t *clock=(volatile uint8_t *)&frame_count;uint8_t high,low;
 do{high=clock[1];low=clock[0];}while(high!=clock[1]);
 return ((uint16_t)high<<8)|low;
}
int main(void){
 uint16_t p1=0,p2=0,simulation_frame=0,simulation_tick=0,now,lag;
 uint8_t active=0,prior_interval=0,interval,steps;
 snes_init();game_init();save_load();
 for(;;){
  snes_begin_frame();render();snes_present(&p1,&p2);if(g.scene!=PLAY)presented_frames++;
  if(g.scene!=PLAY){active=0;game_step(p1,p2);if(g.settings.sound)audio_play(g.sound);save_flush();continue;}
  interval=g.settings.speed==0?4:g.settings.speed==2?1:2;now=clock_now();
  if(!active||interval!=prior_interval||g.tick<simulation_tick){simulation_frame=now-interval;active=1;prior_interval=interval;}
  lag=now-simulation_frame;
  if(lag>(uint16_t)interval*8){simulation_frame=now-(uint16_t)interval*2;simulation_resyncs++;}
  while((int16_t)(clock_now()-simulation_frame)<interval){native_idle();}
  /* Presentation is independent of the simulation cadence. Start its next
     deadline here, after any tick wait, instead of adding another tick wait. */
  last_frame=clock_now();
  while(REG(0x4212)&1){}
  p1=REG(0x4218)|((uint16_t)REG(0x4219)<<8);p2=REG(0x421a)|((uint16_t)REG(0x421b)<<8);
  for(steps=0;steps<3;steps++){
   if(steps&&(int16_t)(clock_now()-simulation_frame)<(int16_t)(interval*2))break;
   simulation_frame+=interval;
   if(steps){render_alive=native_enemy_count();simulation_catchups++;}
   game_step(p1,p2);simulation_tick=g.tick;simulation_updates++;
   if(g.settings.sound)audio_play(g.sound);save_flush();
   if(g.scene!=PLAY){active=0;break;}
  }
 }
 return 0;
}
