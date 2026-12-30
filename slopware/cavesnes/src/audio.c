#ifdef CS_NATIVE65816
#include "common.h"
#include "gamemode.h"
#include "audio.h"
#include "system.h"
#include "sfx_cache.h"

/* Ports to the sound processor. */
#define APU_PORT(n) (*(volatile uint8_t *)(uint32_t)(0x2140+(n)))
#define APU_TARGET (*(volatile uint16_t *)(uint32_t)0x2142)
#define SPC_DSP_ADDRESS 0x00f2      /* the data port is the next byte */
#define SPC_BOOT_ROM 0xffc0
#define DSP_FLG 0x6c
#define DSP_FLG_SILENT 0xe0         /* reset, muted, no echo writes */

static uint8_t apu_answers(uint8_t port,uint8_t value) {
    for(uint16_t tries=0xffff;tries;--tries)if(APU_PORT(port)==value)return 1;
    return 0;
}
/* Opens a block at a sound RAM address, or starts the program there. */
static uint8_t boot_rom_target(uint16_t address,uint8_t block,uint8_t token) {
    APU_TARGET=address;APU_PORT(1)=block;APU_PORT(0)=token;
    return apu_answers(0,token);
}
static uint8_t boot_rom_byte(uint8_t index,uint8_t value) {
    APU_PORT(1)=value;APU_PORT(0)=index;
    return apu_answers(0,index);
}
/* Power-on leaves the sound registers undefined, and the music driver writes
 * only those it uses. The sound processor's boot ROM stores bytes wherever it
 * is told, so it can write the registers itself: two bytes at the address port
 * are a register's number and its value. It is started again at the end, for
 * the loader of the first song. */
void sound_registers_init(void) {
    if(!apu_answers(0,0xaa) || !apu_answers(1,0xbb))return;
    uint8_t token=0xcc;
    for(uint8_t i=0;i<=128;++i) {
        uint8_t reg=i?(uint8_t)(i-1):DSP_FLG;       /* silence comes first */
        if(!boot_rom_target(SPC_DSP_ADDRESS,1,token) ||
           !boot_rom_byte(0,reg) ||
           !boot_rom_byte(1,reg==DSP_FLG?DSP_FLG_SILENT:0))return;
        token=3;                                    /* not the next index */
    }
    boot_rom_target(SPC_BOOT_ROM,0,token);
}

uint8_t songPlaying,songResume,soundChannel;
/* Same 100..0, two-units-per-game-tick curve as pinned GBA audio.c. */
static int16_t songFadeVolume=-1;
extern uint8_t music;
void sound_init(void) {
    songPlaying=songResume=0;soundChannel=1;songFadeVolume=-1;
}
void sound_play(uint8_t id,uint8_t priority) {
    if(cfg_sfx_mute && gamemode!=GM_SOUNDTEST)return;
    if(id>=0x90 && id<0xa0)id-=0x40;
    cs_sfx_request(id,priority);
}
void song_play(uint8_t id) {
    if(cfg_music_mute && gamemode!=GM_SOUNDTEST)id=0;
    music=id;
    if(id==songPlaying)return;
    songResume=songPlaying;songPlaying=id;songFadeVolume=-1;
}
void song_stop(void){song_play(0);}
void song_resume(void){song_play(songResume);}
uint8_t song_get_playing(void){return songPlaying;}
void song_fade_init(void) {
    if(!songPlaying)return;
    songFadeVolume=100;
}
void song_fade_update(void) {
    if(songFadeVolume<0)return;
    songFadeVolume-=2;
    if(songFadeVolume<=0) {
        songFadeVolume=-1;cs_sfx_music_stop();return;
    }
    /* Native normal module gain is100. Preserve its gain while applying
       the same relative linear curve as GBA's800/1024-unit module volume. */
    cs_sfx_music_volume((uint8_t)songFadeVolume);
}
#else
#include "common.h"
#include "gamemode.h"
#include "system.h"
#include "tables.h"
//#include "tools.h"
#include "vdp.h"
//#include "xgm.h"
#include "audio.h"

//#include "gba.h"

//#include <maxmod.h>
//#include "soundbank.h"
//#include "soundbank_bin.h"

// ID of the currently playing song, and backup of the previous,
// used for song_resume()
uint8_t songPlaying, songResume;
// soundChannel cycles between 1-3 to allow 3 sounds to play at once
uint8_t soundChannel;

void sound_init() {
    songPlaying = songResume = 0;
    // Here we are pointing the XGM driver to each sound effect in the game
    // and their length (in frames) indexed in sound_info
    disable_ints;
    z80_request();
    for(uint8_t i = 1; i < SOUND_COUNT; i++) {
    //	uint16_t len = sound_info[i].end-sound_info[i].sound;
        //xgm_pcm_set(0x40 + i, sound_info[i].sound, len > 256 ? len : 256);
    }
    z80_release();
    enable_ints;
    soundChannel = 1;
}

void sound_play(uint8_t id, uint8_t priority) {
	if(id >= 0x90 && id < 0xA0) id -= 0x40;
	//mmEffect((mm_word)sound_info[id].sound);
	return;
	if(cfg_sfx_mute && gamemode != GM_SOUNDTEST) return;
	if(id >= 0x90 && id < 0xA0) id -= 0x40;
	//if(id >= SOUND_COUNT || sound_info[id].end == 0) return;
	//xgm_pcm_play(0x40 + id, priority, soundChannel++);
	if(soundChannel > 3) soundChannel = 1;
}
extern u8 music;
void song_play(uint8_t id) {
	// Muted?
	music = id;
	//play_music_track2(id);
	if(cfg_music_mute && gamemode != GM_SOUNDTEST) {
		if(songPlaying) {
            //xgm_music_pause();
			songPlaying = 0;
		}
		return;
	}
	if(id == songPlaying) return;
	songResume = songPlaying;
	// Track 0 in song_info is NULL, but others could be potentially
	//if(song_info_xm[id].song == 0) {
	//	id = 0;
       //xgm_music_pause();
	//} else {
        //xgm_music_pause();
        vdp_vsync(); aftervsync();
		vdp_vsync();
		//xgm_music_play(song_info[id].song);
	//}

	//int song = song_info_xm[id].song;
	/*if(song == 0)
	{
		//mmStop();
	}
	else if (song == 3 || song == 10 || song == 15 || song == 16)
	{
		//mmStart((mm_word)song_info_xm[id].song, MM_PLAY_ONCE);
	}
	else
	{
		//mmStart((mm_word)song_info_xm[id].song, MM_PLAY_ONCE);
	}*/
	songPlaying = id;
}

void song_stop() {
	song_play(0);
}

void song_resume() {
	song_play(songResume);
}

uint8_t song_get_playing() {
	return songPlaying;
}
#endif
