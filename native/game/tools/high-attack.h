#ifndef LC_HIGH_ATTACK_H
#define LC_HIGH_ATTACK_H
#include "game/battle_scene.h"

#ifdef LC_ZERO_SMC_HIGH_ATTACK
/* Zero-SMC High Attack reorders BattleCommandStream so fixed metadata stays at
 * +0x000..+0x063 and commands[] grows linearly at +0x064 (no split tail). */
static inline BattleCommandStream *stream_tail(void)
{
    return g_battle_command_stream;
}

static inline BattleSceneContext *scene_tail(void)
{
    return g_battle_scene_context;
}

static inline void finish_stream(u32 cursor, u32 length)
{
    (void)cursor;
    (void)length;
}
#else
/* The game owns one scene and its command stream. Only the trailing fields
 * move. Roster records, packet bytes and clocks remain relative to the head. */
extern BattleSceneContext lc_expanded_owner, lc_owner_tail;
extern BattleCommandStream lc_expanded_stream, lc_expanded_tail;
extern const u16 lc_terminal_state;
extern u32 lc_high_water;
extern volatile u32 lc_scanning;
extern u8 *const lc_sources, *const lc_enemies;
extern int (*const lc_round_mode)(void);
extern u32 (*const lc_menu_iterator)(u32);

static inline BattleCommandStream *stream_tail(void)
{
    return g_battle_command_stream == &lc_expanded_stream ?
        &lc_expanded_tail : g_battle_command_stream;
}

static inline BattleSceneContext *scene_tail(void)
{
    return g_battle_scene_context == &lc_expanded_owner ?
        &lc_owner_tail : g_battle_scene_context;
}

static inline void finish_stream(u32 cursor, u32 length)
{
    BattleSceneContext *scene = scene_tail();
    if (g_battle_command_stream == &lc_expanded_stream &&
        length >= sizeof(lc_expanded_stream.commands) && cursor + 3 >= length &&
        scene->result_phase <= 1 && lc_terminal_state == 0xffff) {
        scene->result_phase = 5;
        scene->phase_timer = 0;
    }
}
#endif
#endif
