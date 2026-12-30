#ifndef CAVESNES_SFX_CACHE_H
#define CAVESNES_SFX_CACHE_H
#include <stdint.h>
enum { CS_SFX_OK=0, CS_SFX_PENDING=1, CS_SFX_TOO_LARGE=6,
       CS_SFX_NO_VOICE=9, CS_SFX_UNKNOWN=17, CS_SFX_QUEUE_FULL=18 };
typedef struct {
    uint16_t requests,played,uploads,evictions,preemptions,queue_full;
    uint8_t last_id,last_status;
} cs_sfx_diagnostics;
extern volatile cs_sfx_diagnostics cs_sfx_stats;
void cs_sfx_reset(void);
/* Request the mailbox song asynchronously;255 means stop music. SFX arriving
 * while its bank uploads remain queued until the new budget is published. */
void cs_sfx_song(void);
void cs_sfx_music_volume(uint8_t volume);
void cs_sfx_music_stop(void);
uint8_t cs_sfx_prefetch(uint8_t id);
uint8_t cs_sfx_request(uint8_t id,uint8_t priority);
void cs_sfx_service(void);
void cs_sfx_poll(void);
/* A checkpoint only while a streamed effect's ring has a refill due. */
void cs_sfx_stream_poll(void);
/* Start of a gameplay update: bound audio checkpoints until its cs_sfx_service(). */
void cs_sfx_frame(void);
/* Visible-idle scheduling only: no cache allocation, eviction or stream start. */
uint8_t cs_sfx_idle_pending(void);
void cs_sfx_idle_step(void);
void cs_sfx_stop(void);
#endif
