#include "game.h"
#include "game_audio.h"
#include "port/snes.h"
volatile uint8_t perf_stage;
int main(void) {
    uint16_t pad,old=0;
    snes_init();g.state=TITLE;g.sound=255;g.dirty=1;game_audio_init();
    for(;;) {
        perf_stage=1;render();perf_stage=2;pad=snes_present();
        perf_stage=3;
        game_tick(pad,pad&~old);old=pad;
        perf_stage=4;game_audio_update(frame_count);
    }
}
