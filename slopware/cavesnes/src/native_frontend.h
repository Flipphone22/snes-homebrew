#ifndef CS_NATIVE_FRONTEND_H
#define CS_NATIVE_FRONTEND_H
#include <stdint.h>
/* Exclusive unloaded-world profile. Two complete224-line BG3 images,
 * decorative BG2 art, and separate text/image maps. Addresses are words. */
#define CS_FRONTEND_A_WORD 0x2000u
#define CS_FRONTEND_B_WORD 0x4000u
#define CS_FRONTEND_IMAGE_WORD 0x6000u
#define CS_FRONTEND_TEXT_MAP_WORD 0x7000u
#define CS_FRONTEND_IMAGE_MAP_WORD 0x7800u
#define CS_FRONTEND_CANVAS_BYTES 14352u
#define CS_FRONTEND_IMAGE_BYTES 6144u
#define CS_FRONTEND_CACHE_BYTES 256u
typedef struct {const uint8_t *tiles;const uint16_t *map,*palette;uint16_t bytes;} CSFrontendImage;
extern const CSFrontendImage cs_frontend_images[3];
extern const uint16_t cs_frontend_text_map[1024];
extern const char *const cs_frontend_song_names[45];
extern const uint8_t cs_frontend_song_available[45];
enum {CS_FRONT_NONE=0,CS_FRONT_TITLE,CS_FRONT_FILES,CS_FRONT_SOUND,CS_FRONT_CONFIG};
extern uint8_t cs_frontend_active,cs_frontend_page,cs_frontend_cursor,cs_frontend_mode;
extern uint8_t cs_frontend_bank,cs_frontend_pending;
extern uint16_t cs_frontend_commits;
uint8_t cs_frontend_main(void);
uint16_t cs_frontend_atomic_bytes(void);
__attribute__((noinline)) void cs_frontend_commit(void);
#endif
