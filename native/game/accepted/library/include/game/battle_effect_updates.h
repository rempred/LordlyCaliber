#ifndef OB64_GAME_BATTLE_EFFECT_UPDATES_H
#define OB64_GAME_BATTLE_EFFECT_UPDATES_H

typedef void (*BattleEffectUpdate)(unsigned short command, void *effect, void *animation);
extern BattleEffectUpdate g_battle_effect_update_table[];
void battle_effect_spawn(void *record, int kind, int value);
void battle_effect_update_all(void);
void battle_effect_draw_digit_rectangles(unsigned char *rectangles, int x, int y);

void battle_effect_update_digit_reveal(unsigned short command, void *effect, void *animation);
void battle_effect_update_digit_spread(unsigned short command, void *effect, void *animation);
void battle_effect_update_class_selected_scale(unsigned short command, void *effect, void *animation);
void battle_effect_update_staggered_slices(unsigned short command, void *effect, void *animation);
void battle_effect_update_image_3_motion(unsigned short command, void *effect, void *animation);
void battle_effect_update_image_2_offsets(unsigned short command, void *effect, void *animation);
void battle_effect_update_image_5_bounds(unsigned short command, void *effect, void *animation);
void battle_effect_update_image_pair_7_8(unsigned short command, void *effect, void *animation);
void battle_effect_update_image_pair_7_9(unsigned short command, void *effect, void *animation);
void battle_effect_update_alternating_strips(unsigned short command, void *effect, void *animation);
void battle_effect_update_image_pair_6_8(unsigned short command, void *effect, void *animation);
void battle_effect_update_image_10_scale(unsigned short command, void *effect, void *animation);
void battle_effect_update_keyed_fade(unsigned short command, void *effect, void *animation);
void battle_effect_update_fading_pair_13_14(unsigned short command, void *effect, void *animation);
void battle_effect_update_fading_pair_15_16(unsigned short command, void *effect, void *animation);
void battle_effect_update_fading_digits_and_image(unsigned short command, void *effect, void *animation);
void battle_effect_update_image_18_scale(unsigned short command, void *effect, void *animation);

#endif
