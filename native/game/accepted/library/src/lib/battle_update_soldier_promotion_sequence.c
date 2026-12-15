#include "game/battle_scene.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"

void battle_dispatch_state_selector(s32 k);
extern const char D_801E675C[];
extern s32 D_801CE8FC;
int sprintf(char *, const char *, ...);
void battle_show_message(signed char *s, s32 k);
void func_001F0F90(void *record);
void battle_scene_remove_secondary_node(void *);
typedef struct {
    u8 pad[0x34];
    s16 alpha;
} Spr213;
typedef struct {
    Spr213 *a;
    u8 pad[8];
    Spr213 *b;
} Pair213;
void battle_update_soldier_promotion_sequence(void) {
    char buf[0x80];
    s32 t = g_battle_scene_context->phase_timer;
    Pair213 *old = (Pair213 *)g_battle_scene_context->slot_6050.promoted_soldier;
    u8 *u = (u8 *)g_battle_scene_context->promoted_replacement;
    s32 v;
    s32 w;
    if (t == 0) {
        sprintf(buf, D_801E675C, g_player_character_records[u[0xF6]].record.name,
                      class_get_name(u[0x4B], u[0x4F]));
        battle_show_message((signed char *)buf, 0);
    } else if (t >= 10) {
        if (t < 50) {
            Pair213 *nw = (Pair213 *)u;
            v = nw->a->alpha + 8;
            if (v >= 0x100) {
                v = 0xFF;
            }
            nw->a->alpha = v;
            v = nw->b->alpha + (u32)D_801CE8FC / 30;
            if ((u32)D_801CE8FC < v) {
                v = D_801CE8FC;
            }
            nw->b->alpha = v;
            v = old->a->alpha - 8;
            if (v < 0) {
                v = 0;
            }
            old->a->alpha = v;
            w = old->b->alpha - (s32)D_801CE8FC / 30;
            if (w < 0) {
                w = 0;
            }
            old->b->alpha = w;
        } else {
            func_001F0F90((u8 *)old->a);
            battle_scene_remove_secondary_node((u8 *)old->b);
            old->b = ((void *)0);
            old->a = ((void *)0);
            battle_dispatch_state_selector(7);
            return;
        }
    }
    g_battle_scene_context->phase_timer++;
}
