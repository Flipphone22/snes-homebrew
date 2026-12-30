#ifndef CS_NATIVE_CREDITS_H
#define CS_NATIVE_CREDITS_H
#include <stdint.h>
/* Exclusive Mode5 profile. Addresses are VRAM words; byte capacities below.
 * OBJ remains unchanged. Text has448 resident16x8 2bpp pairs, including blank. */
#define CS_CREDITS_SCENE_WORD 0x2000u
#define CS_CREDITS_SCENE_BYTES 28672u
#define CS_CREDITS_SCENE_MAP_WORD 0x5800u
#define CS_CREDITS_TEXT_WORD 0x6000u
#define CS_CREDITS_TEXT_SLOTS 448u
#define CS_CREDITS_TEXT_MAP_WORD 0x7c00u
enum {CCR_TEXT,CCR_ICON,CCR_WAIT,CCR_MOVE,CCR_SONG,CCR_SONG_FADE,CCR_FLAG_JUMP,CCR_JUMP,CCR_LABEL,CCR_PALETTE,CCR_LOADPXE,CCR_END};
typedef struct {uint16_t a,b;uint8_t cmd;} CSCreditCommand;
typedef struct {const uint8_t *packed;const uint16_t *map,*palette;uint16_t packed_bytes,tile_bytes;} CSCreditImage;
typedef struct {uint16_t row0,row1;uint8_t y;} CSCreditPatch;
extern const CSCreditCommand cs_credit_commands[];
extern const uint16_t cs_credit_command_count,cs_credit_text_indices[],cs_credit_row_offsets[];
extern const uint8_t cs_credit_row_data[];
extern const uint16_t cs_credit_infirmary_map[],cs_credit_infirmary_pal[96];
extern const uint8_t cs_credit_infirmary_pal_count;
extern const CSCreditPatch cs_credit_patches[];
extern const uint8_t cs_credit_text_data[];
extern const uint32_t cs_credit_text_offsets[];
extern const CSCreditImage cs_credit_images[20],cs_credit_stages[7];
extern const uint8_t cs_credit_stage_ids[7];
extern uint8_t cs_credits_active;
extern uint8_t cs_credits_infirmary;
extern uint8_t cs_credits_error;
extern uint16_t cs_credits_ticks,cs_credits_commits,cs_credits_text_commits,cs_credits_images,cs_credits_vm_pc,cs_credits_back;
void credits_main(void);
void credits_show_image(uint16_t id);
void credits_clear_image(void);
void cs_credits_fade(uint8_t out);
__attribute__((noinline)) uint16_t cs_credits_atomic_bytes(void);
__attribute__((noinline)) void cs_credits_commit(void);
void cs_credits_load_stage(uint16_t id);
#endif
