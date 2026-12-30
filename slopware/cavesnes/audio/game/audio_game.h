#ifndef CAVESNES_AUDIO_GAME_H
#define CAVESNES_AUDIO_GAME_H
#include <stdint.h>
/* Existing native audio ownership: $0200..$0308; compiler frames start $0309.
 * C callers serialize cache/mailbox changes with the driver lock. Optional
 * timer IRQ service enters only the private assembly pump, never C frames.
 * Functions have no arguments: the mailbox avoids legacy stack conventions.
 */
typedef struct {
    uint8_t song_index;
    uint8_t effect_id;
    uint8_t module_volume;
    uint8_t error;
    uint8_t busy_mask;
    uint8_t allowed_mask;
    uint16_t cache_start;
    uint16_t cache_end;
    uint16_t effect_size;
    uint16_t target;
    uint8_t voice_mask;
    uint8_t permanent_mask;
} cs_audio_mailbox;
#define CS_AUDIO_MAILBOX (*(volatile cs_audio_mailbox *)(uint32_t)0x02c0)
void cs_audio_boot(void);
void cs_audio_song(void);
void cs_audio_sfx(void);
void cs_audio_service(void);
void cs_audio_stop_music(void);
void cs_audio_stop_sfx(void);
void cs_audio_volume(void);
void cs_audio_busy(void);
void cs_audio_upload(void);
void cs_audio_play(void);
void cs_audio_stop_voice(void);
void cs_audio_stream(void);
void cs_audio_poll(void);
/* Eight acknowledged steps for visible-time idle; same serialized ABI. */
void cs_audio_poll_idle(void);
void cs_audio_cancel_upload(void);
/* Queued controls use the shared pump. The cache retires final ACKs from
 * state5 or the IRQ completion latch; validity is never published early. */
void cs_audio_queue_play(void);
void cs_audio_queue_busy(void);
void cs_audio_irq_enable(void);
void cs_audio_queue_stream(void);
void cs_audio_queue_song(void);
void cs_audio_queue_stop_sfx(void);
void cs_audio_queue_stop_voice(void);
void cs_audio_queue_volume(void);
void cs_audio_queue_stop_music(void);
/* Loader word job: target is a checked SPC address, effect_size its value.
 * Completion15 belongs to the loader and must retire before cache polling. */
void cs_audio_queue_word(void);
/* Resident-loader jobs share the same acknowledged bus. Caller holds the
 * audio lock while setting aio_source; byte count must be a multiple of9. */
void cs_audio_queue_data(void);
void cs_audio_queue_command(void);
void cs_audio_select_resident_song(void);
void cs_audio_finish_resident_song(void);
#endif
