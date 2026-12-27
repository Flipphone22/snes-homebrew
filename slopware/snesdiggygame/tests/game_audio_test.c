#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "game_audio.h"
#include "../audio/host/audio.h"
Game g;
uint8_t game_machine_flags;
volatile uint8_t audio_ready=1,audio_queued;
static uint8_t op[128],a[128],b[128],n,fail_op,recoverable;
static uint16_t serviced;
uint8_t audio_enqueue(uint8_t o,uint8_t x,uint8_t y) {
    if(o==fail_op)return 0;
    assert(n<128);op[n]=o;a[n]=x;b[n++]=y;return 1;
}
uint8_t audio_set_depth(uint16_t d){return audio_enqueue(AUDIO_SET_DEPTH,d,d>>8);}
uint8_t audio_set_scene(uint8_t s){return audio_enqueue(AUDIO_SET_SCENE,s,0);}
uint8_t audio_machine_state(uint8_t s){return audio_enqueue(AUDIO_MACHINE_STATE,s,0);}
void audio_service(uint16_t f){serviced=f;}
uint8_t audio_recover(void){if(recoverable)audio_ready=1;return recoverable;}
static int find(uint8_t o) {int i;for(i=n-1;i>=0;i--)if(op[i]==o)return i;return -1;}
static void expect(uint8_t o,uint16_t value) {int i=find(o);assert(i>=0);assert(a[i]+256*b[i]==value);}
int main(void) {
    memset(&g,0,sizeof(g));g.sound=255;game_audio_init();
    game_audio_update(10);expect(AUDIO_SET_SCENE,AUDIO_SCENE_TITLE);expect(AUDIO_SET_DEPTH,0);
    n=0;game_audio_update(12);assert(n==0);
    g.state=PLAY;g.y=510*16;g.depth=600;game_audio_update(14);
    expect(AUDIO_SET_SCENE,AUDIO_SCENE_WORLD);expect(AUDIO_SET_DEPTH,510);
    n=0;g.y=100*16;game_audio_update(16);expect(AUDIO_SET_DEPTH,100); /* ascent, not record depth */
    n=0;game_machine_flags=3;game_audio_update(18);expect(AUDIO_MACHINE_STATE,3);
    n=0;game_audio_update(46);assert(n==0);game_audio_update(48);expect(AUDIO_MACHINE_STATE,3);
    n=0;g.state=PAUSE;game_audio_update(50);expect(AUDIO_SET_SCENE,AUDIO_SCENE_PAUSE);
    expect(AUDIO_MACHINE_STATE,0);expect(AUDIO_MUSIC_GAIN,16);
    n=0;g.state=PLAY;game_audio_update(52);expect(AUDIO_MACHINE_STATE,3);expect(AUDIO_MUSIC_GAIN,32);
    n=0;game_machine_flags=1;game_audio_update(54);expect(AUDIO_MACHINE_STATE,1);
    n=0;game_machine_flags=0;game_audio_update(56);expect(AUDIO_MACHINE_STATE,0);
    n=0;g.state=SHOP;game_audio_update(58);expect(AUDIO_SET_DEPTH,0);expect(AUDIO_SET_SCENE,AUDIO_SCENE_SHOP);
    n=0;g.state=DEAD;game_audio_update(60);expect(AUDIO_SET_SCENE,AUDIO_SCENE_RESCUE);
    n=0;g.state=WIN;game_audio_update(62);expect(AUDIO_SET_SCENE,AUDIO_SCENE_VICTORY);
    n=0;g.state=PLAY;g.y=300*16;fail_op=AUDIO_SET_DEPTH;game_audio_update(64);assert(find(AUDIO_SET_DEPTH)<0);
    n=0;fail_op=0;game_audio_update(66);expect(AUDIO_SET_DEPTH,300);
    n=0;audio_ready=0;game_audio_update(68);assert(n==0);
    recoverable=1;game_audio_update(70);expect(AUDIO_SET_SCENE,AUDIO_SCENE_WORLD);
    expect(AUDIO_SET_DEPTH,300);expect(AUDIO_MACHINE_STATE,0);expect(AUDIO_MUSIC_GAIN,32);
    n=0;g.sound=11;game_audio_update(72);expect(AUDIO_SFX,6+4*256);
    n=0;g.sound=14;game_audio_update(74);assert(n==0); /* no invalid legacy effect ID */
    g.sound=2;audio_queued=12;game_audio_update(76);assert(n==0);
    audio_queued=0;g.sound=255;game_machine_flags=2;game_audio_update(65530);
    n=0;game_audio_update(24);expect(AUDIO_MACHINE_STATE,2);assert(serviced==24);
    n=0;g.state=PLAY;g.sound=0;g.message_id=4;game_audio_update(26);expect(AUDIO_SFX,0+4*256);
    n=0;g.sound=6;game_audio_update(28);expect(AUDIO_SFX,11+4*256);
    n=0;g.sound=2;g.message_id=9;game_audio_update(30);expect(AUDIO_SFX,10+4*256);
    n=0;g.sound=2;g.message_id=5;game_audio_update(32);expect(AUDIO_SFX,2+4*256);
    n=0;g.sound=7;game_audio_update(34);expect(AUDIO_SFX,12+4*256);
    n=0;g.state=WIN;game_audio_update(36);expect(AUDIO_SFX,7+4*256);
    puts("PASS gameplay audio: current depth, scenes, machines, refresh wrap, retries, recovery, event mapping");
    return 0;
}
