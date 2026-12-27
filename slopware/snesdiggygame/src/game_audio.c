#include "game.h"
#include "game_audio.h"
#include "../audio/host/audio.h"

/* Gameplay mix: music is 6 dB below the original integration; SFX stay at 64. */
#define MUSIC_GAIN_PLAY 32
#define MUSIC_GAIN_DUCKED 16

/* Main-loop only. Remember accepted intents, and retry controls before effects. */
static uint8_t last_scene,last_gain,last_machine,synced;
static uint16_t last_depth,machine_frame;
void game_audio_init(void) {
    last_scene=last_gain=last_machine=255;last_depth=65535;synced=0;
}
void game_audio_update(uint16_t frame) {
    uint8_t scene,gain,machine,id;
    uint16_t depth=g.y>0?(uint16_t)g.y>>4:0;
    audio_service(frame);
    if(!audio_ready) {
        game_audio_init();
        if(!audio_recover())return;
    }
    scene=AUDIO_SCENE_WORLD;gain=MUSIC_GAIN_PLAY;
    switch(g.state) {
        case TITLE:scene=AUDIO_SCENE_TITLE;depth=0;break;
        case SHOP:scene=AUDIO_SCENE_SHOP;depth=0;break;
        case BUILD:case PAUSE:case HELP:scene=AUDIO_SCENE_PAUSE;gain=MUSIC_GAIN_DUCKED;break;
        case DEAD:scene=AUDIO_SCENE_RESCUE;gain=MUSIC_GAIN_DUCKED;break;
        case WIN:scene=AUDIO_SCENE_VICTORY;break;
    }
    machine=scene==AUDIO_SCENE_WORLD?game_machine_flags:0;
    if(scene!=last_scene) {
        if(!audio_set_scene(scene))return;
        last_scene=scene;last_machine=255;
    }
    if(gain!=last_gain) {
        if(!audio_enqueue(AUDIO_MUSIC_GAIN,gain,0))return;
        last_gain=gain;
    }
    if(!synced||depth!=last_depth) {
        if(!audio_set_depth(depth))return;
        last_depth=depth;synced=1;
    }
    if(machine!=last_machine||(machine&&(uint16_t)(frame-machine_frame)>=30)) {
        if(!audio_machine_state(machine))return;
        last_machine=machine;machine_frame=frame;
    }
    /* Legacy event IDs are not protocol IDs. Drill strikes use the held loop. */
    switch(g.sound) {
        case 0:id=0;break; /* productive drill hit */
        case 1:id=1;break; /* rock breaks */
        case 2:id=(g.message_id==5||g.message_id==6||g.message_id==20)?2:10;break; /* money vs equipment */
        case 3:id=3;break; /* shop opens */
        case 4:id=4;break; /* ore collected */
        case 5:id=5;break; /* rescue */
        case 6:id=11;break; /* blocked mining */
        case 7:id=g.state==WIN?7:12;break; /* victory / station */
        case 11:if(game_machine_flags&AUDIO_MACHINE_JET)return;id=6;break;
        default:return;
    }
    /* Reserve queue space for state changes; expendable events never retry. */
    if(audio_queued<AUDIO_QUEUE_SIZE-4)audio_enqueue(AUDIO_SFX,id,4);
}
