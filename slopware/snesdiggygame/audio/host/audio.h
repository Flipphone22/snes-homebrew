#ifndef DEEP_AUDIO_HOST_H
#define DEEP_AUDIO_HOST_H
#include <stdint.h>
#include "../protocol.h"
/* ROM references remain bank+offset even with a 16-bit C pointer ABI. */
typedef struct { uint8_t bank; uint16_t offset; } AudioRom;
extern volatile uint8_t audio_ready, audio_status, audio_timeouts;
extern volatile uint8_t audio_overflow, audio_completed, audio_queued;
extern volatile uint8_t audio_coalesced;
extern volatile uint8_t audio_queries,audio_reply_selector,audio_reply_index;
extern volatile uint8_t audio_reply_lo,audio_reply_hi;
#ifdef AUDIO_TEST_HOOKS
extern volatile uint8_t audio_fault_ack;
#endif
uint8_t audio_boot(void);
uint8_t audio_enqueue(uint8_t opcode,uint8_t a,uint8_t b);
/* Consecutive unsent depth requests replace the last queued target. */
uint8_t audio_set_depth(uint16_t world_row);
/* Successful replies update the four audio_reply_* bytes, then audio_queries.
 * Ports 2/3 hold query data until the next non-query command restores heartbeat. */
uint8_t audio_query(uint8_t selector,uint8_t index);
/* Ready, with no unsent command and no outstanding ACK. Does not wait. */
uint8_t audio_idle(void);
uint8_t audio_machine_state(uint8_t flags);
uint8_t audio_set_scene(uint8_t scene);
/* Call regularly with wrapping frame clock. Never spins on a runtime ACK. */
void audio_service(uint16_t frame);
/* Recover a timed-out single outstanding command after its late ACK arrives.
 * Pending unsent commands are discarded on timeout; no blind retransmission. */
uint8_t audio_recover(void);
#endif
