/*
 * Advance the battle command meter with time steps and damage points.
 * Each new charge at the 260-point threshold starts a 20-tick countdown.
 */
#include "game/battle_scene.h"

typedef struct {
    u32 countdown[3];
} BattleProgressCountdown;

#define PROGRESS_VALUE (g_battle_scene_context->field_01AC)
#define PROGRESS_PHASE (g_battle_scene_context->field_01B0)
#define PROGRESS_COUNTDOWN (((BattleProgressCountdown *)g_battle_scene_context->field_01B4)->countdown)
extern int battle_get_clash_flag_08(void);
extern int battle_get_session_flags(void);

void func_0021AE6C(float step, unsigned int extra)
{
    if (PROGRESS_COUNTDOWN[0]) PROGRESS_COUNTDOWN[0]--;
    if (PROGRESS_COUNTDOWN[1]) PROGRESS_COUNTDOWN[1]--;
    if (PROGRESS_COUNTDOWN[2]) PROGRESS_COUNTDOWN[2]--;

    switch ((u32)PROGRESS_PHASE) {
    case 0: PROGRESS_VALUE += step * 260.0 / 30.0; break;
    case 1: PROGRESS_VALUE += step * 260.0 / 600.0; break;
    case 2: PROGRESS_VALUE += step * 260.0 / 1200.0; break;
    }
    PROGRESS_VALUE += extra * 260.0 / 150.0;
    while (PROGRESS_VALUE >= 260.0) {
        PROGRESS_VALUE -= 260.0;
        PROGRESS_PHASE++;
        switch ((u32)PROGRESS_PHASE) {
        case 1: PROGRESS_COUNTDOWN[0] = 20; break;
        case 2: PROGRESS_COUNTDOWN[1] = 20; break;
        case 3: PROGRESS_COUNTDOWN[2] = 20; break;
        default:
            PROGRESS_VALUE = 0;
            PROGRESS_PHASE = 3;
        }
    }
    if ((battle_get_clash_flag_08() || battle_get_session_flags()) && (u32)PROGRESS_PHASE >= 2) {
        PROGRESS_PHASE = 2;
        PROGRESS_VALUE = 260.0f;
    }
}
