// NES level preview flush wrapper. Uses generated banked frame routines.
#include <stdint.h>
#include <mapper.h>

extern uint8_t s_delta_active;

typedef void (*flush_fn_t)(void);

#define LP_PREVIEW_DISPATCH_BANK_A 0u
#define LP_PREVIEW_DISPATCH_BANK_B 1u
#define LP_PREVIEW_LAST_LEVEL 31u
#define LP_PREVIEW_MAX_PRG_BANK 30u

extern const uint8_t lp_preview_max_segments;
extern const uint16_t lp_level_frame_offsets[];
extern const uint8_t lp_level_frame_counts[];
extern const uint8_t lp_frame_banks_a[];
extern const uint8_t lp_frame_banks_b[];
extern const flush_fn_t lp_flush_table_a[];
extern const flush_fn_t lp_flush_table_b[];

uint8_t s_animFlushBank;
flush_fn_t s_animFlushFn;

void nes_level_preview_prepare_delta(uint8_t level, uint8_t variant, uint8_t anim_frame) {
    uint16_t frame_index;
    uint8_t dispatch_bank;

    if (level > LP_PREVIEW_LAST_LEVEL) {
        level = 1u;
    }
    set_prg_bank(LP_PREVIEW_DISPATCH_BANK_A);
    if (anim_frame >= lp_level_frame_counts[level]) {
        set_prg_bank(0);
        s_delta_active = 0u;
        return;
    }

    frame_index = (uint16_t)(lp_level_frame_offsets[level] + anim_frame);
    dispatch_bank = ((variant & 1u) == 0u) ? LP_PREVIEW_DISPATCH_BANK_A : LP_PREVIEW_DISPATCH_BANK_B;
    set_prg_bank(dispatch_bank);
    if ((variant & 1u) == 0u) {
        s_animFlushBank = lp_frame_banks_a[frame_index];
        s_animFlushFn = lp_flush_table_a[frame_index];
    } else {
        s_animFlushBank = lp_frame_banks_b[frame_index];
        s_animFlushFn = lp_flush_table_b[frame_index];
    }
    if (s_animFlushBank > LP_PREVIEW_MAX_PRG_BANK) {
        set_prg_bank(0);
        s_delta_active = 0u;
        return;
    }
    set_prg_bank(0);
    s_delta_active = 1u;
}

void nes_level_preview_flush_ppu_writes(uint8_t level, uint8_t variant) {
    (void)level;
    (void)variant;

    if (!s_delta_active) {
        return;
    }

    set_prg_bank(s_animFlushBank);
    s_animFlushFn();
    set_prg_bank(0);
    s_delta_active = 0u;
}
