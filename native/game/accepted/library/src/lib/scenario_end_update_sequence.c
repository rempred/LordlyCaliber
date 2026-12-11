#include "game/scenario_1b_scene.h"
#include "game/panel_constructor.h"
#include "game/sound_channel_services.h"

extern Panel *D_8021CA00[2];
extern u8 D_8018F481, D_8021C74C, D_8021C7F8;
extern struct {
    u8 count;
} D_8021C748;
#define TARGET_COUNT D_8021C748.count
extern u8 D_8021C9B0, D_8021C9D0, D_8021C9D1, D_8021C9D2, D_8021C9D3;
extern u8 D_8021C9DC, D_8021C9DD, D_8021C9DE;
extern s32 D_8021C9D4, D_8021C9D8, D_8021C960, D_8021C744, D_8021C7D0[][2];
extern float *D_8018F58C;
extern u16 *D_801F0CA0, *D_800C4BDC;
extern const double D_8021C868, D_8021C870, D_8021C878, D_8021C880;
extern const double D_8021C888, D_8021C890, D_8021C898, D_8021C8A0, D_8021C8A8, D_8021C8B0, D_8021C8B8,
    D_8021C8C0, D_8021C8C8, D_8021C8D0, D_8021C8D8, D_8021C8E0, D_8021C8E8, D_8021C8F0, D_8021C8F8,
    D_8021C900, D_8021C908, D_8021C910;
extern SoundChannel D_800EB1F0, D_800EB240, D_800EB290;
void func_001B5D48(void), func_001B5EC4(void);
void func_00052284(Panel *);
void **func_001B902C(void);
void func_001B9120(u8 **);
void func_0015DF10(u32);
s32 rand(void);
void *resource_free(void *);

/* Orchestrates the scenario-end victory banner, rewards display, undead unit
 * revival, and post-battle Angel Knight / Zombie transformation sequence. */
void scenario_end_update_sequence(void)
{
    s32 i, phase;
    ParticleNode *node;
    if (D_8021C74C && !g_scenario_end_active) {
        if (D_8018F481 == 0x36) {
            D_8021C9D4 = 64;
            D_8021CB28 = 0;
            D_8021CA00[0] = 0;
            D_8021CA00[1] = 0;
            D_8021C9B0 = 1;
            g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_IDLE;
            D_8021C9D0 = 0;
            D_8021C9D2 = 0;
            D_8021C9D1 = 0;
            D_8021C9D8 = 0;
            D_8021C9DE = 0;
            D_8021C9DC = 0;
            D_8021C9DD = 0;
            D_8021C74C = 0;
            D_8021C9DD = TARGET_COUNT;
        } else {
            D_8021CB28 = 0;
            D_8021CA00[0] = 0;
            D_8021CA00[1] = 0;
            func_001B2670();
            func_0003fb94(&D_800EB290, 0x286);
            D_8021C9D3 = rand() % 24 + 32;
            D_8021C9B0 = 1;
            D_8021C9D0 = 1;
            D_8021C9D4 = 0;
            g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_IDLE;
            D_8021C9D2 = 0;
            D_8021C9D1 = 0;
            D_8021C9D8 = 0;
            D_8021C9DE = 0;
            D_8021C9DC = 0;
            D_8021C9DD = 0;
        }
        func_001B5D48();
        g_scenario_end_active = 1;
        D_8021C960 = 900;
        return;
    }
    if (!g_scenario_end_active)
        return;
    if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
        if (D_8021C9D4 >= 237 && !D_8021C9D1 && D_8021C9DD == TARGET_COUNT)
            D_8021C9D2 = 1;
        if (D_8021C9D4 >= 269 && !D_8021C9D2 && D_8018F481 != 0x36) {
            D_8021C9D2 = 1;
            D_8021C960 = D_8021C9D4 + 300;
            D_8021C9DC = 0;
            D_8021C9DE = 0x80;
            D_8021C9DD = TARGET_COUNT;
            for (i = 0; i < 3; i++)
                D_8021CAB0[i].active = 0;
            for (i = 0; i < 5 && i < D_8021C9DD; i++) {
                D_8021CA10[i].primary = 1;
                D_8021CA10[i].mirror = 1;
                D_8021CA10[i].list = 1;
                D_8021CA10[i].x = D_8021C7D0[i][0];
                D_8021CA10[i].y = D_8021C7D0[i][1];
            }
            D_8021C9D8 = D_8021C744;
        } else if (D_8021C9D2)
            D_8021C9D4 = D_8021C960;
    }
    if (D_8021C9D4 == 64 && !D_8021CA00[0]) {
        D_8021CA00[0] = func_00051eb0(0, 0, func_001B4B84, 40, 20, 280, 220, 0, 0, 320, 240);
        D_8021CA00[0]->flags |= 3;
    } else if (D_8021C9D4 == 236 && !D_8021CA00[1] && D_8018F481 != 0x36) {
        D_8021CA00[1] = func_00051eb0(0, 0, func_001B4F74, 156, 156, 164, 164, 64, 110, 256, 210);
        D_8021CA08 = (SprSet **)func_001B902C();
        D_8021CA10[0].list = 1;
        D_8021CA10[0].primary = 1;
        D_8021CA10[0].mirror = 1;
        D_8021CA10[0].x = 86;
        D_8021CA10[0].slot = 0;
        D_8021CA10[0].y = 136;
        D_8021CA10[0].timer = 0;
        for (i = 4; i >= 0; i--)
            D_8021CA10[i].active = 0;
        D_8021C9DE = 0x80;
    } else if (D_8021C9D4 == 252 && D_8018F481 != 0x36)
        D_8021C9D1 = 1;
    if (D_8018F481 == 0x36)
        D_8021C9D4 += D_8021C9D4 >= 237 ? 6 : 2;
    else
        D_8021C9D4++;
    if (D_8021C9D4 >= 0xFFFF)
        D_8021C9D4 = 0xFFFF;
    if (D_8021C9D4 > D_8021C960 && D_8021C9DD == TARGET_COUNT && !D_8021C9D1 && D_8021CA00[0])
        D_8021C9B0 = 3;
    if (D_8021C9DE & 0x80) {
        if (D_8021C9DD + D_8021C9DC < TARGET_COUNT && D_8021C9DC < 3) {
            func_001B29CC();
            D_8021C9DC++;
        }
        if (D_8021C9DC)
            for (i = 0; i < 3; i++) {
                if (D_8021CAB0[i].active) {
                    D_8021CAB0[i].x += D_8021CAB0[i].vx;
                    D_8021CAB0[i].y -= D_8021CAB0[i].vy;
                    if (D_8021CAB0[i].x > D_8021C868 && D_8021CAB0[i].x < D_8021C870 &&
                        D_8021CAB0[i].y > D_8021C878 && D_8021CAB0[i].y < D_8021C880) {
                        D_8021CAB0[i].active = 0;
                        D_8021C9DC--;
                        if (D_8021C9DD)
                            D_8021C9DE = 0x81;
                        D_8021C9DD++;
                        if (!D_8021C9D1 && D_8021C9DD == TARGET_COUNT)
                            D_8021C960 = D_8021C9D4 + 300;
                    }
                    if (D_8021CAB0[i].timer <= 0) {
                        if (++D_8021CAB0[i].slot >= (u32)D_8021CA08[0]->l[0].n)
                            D_8021CAB0[i].slot = 0;
                        D_8021CAB0[i].timer = D_8021CA08[0]->l[0].v[D_8021CAB0[i].slot];
                    }
                    D_8021CAB0[i].timer--;
                }
            }
        if (D_8021C9DE & 127) {
            phase = D_8021C9DE & 127;
            for (i = 1; i < 5 && i < D_8021C9DD; i++) {
                D_8021CA10[i].primary = 0;
                D_8021CA10[i].mirror = 1;
                D_8021CA10[i].list = 0;
                D_8021CA10[i].x = D_8021C7D0[i - 1][0] + phase * 3;
                D_8021CA10[i].y = D_8021C7D0[i - 1][1] - phase;
            }
            if (D_8021C9DE == 0x81) {
                func_0003fb94(&D_800EB240, 0x1B0);
                func_0003fb94(&D_800EB240, 0x1AF);
            }
            if (++D_8021C9DE == 0x88) {
                D_8021C9DE = 0x80;
                for (i = 1; i < 5 && i < D_8021C9DD; i++) {
                    D_8021CA10[i].primary = 1;
                    D_8021CA10[i].mirror = 1;
                    D_8021CA10[i].list = 1;
                    D_8021CA10[i].x = D_8021C7D0[i][0];
                    D_8021CA10[i].y = D_8021C7D0[i][1];
                }
            }
        }
        if (D_8021C9DD)
            for (i = 0; i < 5 && i < D_8021C9DD; i++) {
                if (D_8021CA10[i].timer <= 0) {
                    if (!D_8021CA10[i].list) {
                        if (++D_8021CA10[i].slot >= D_8021CA08[0]->l[0].n)
                            D_8021CA10[i].slot = 0;
                        D_8021CA10[i].timer = D_8021CA08[0]->l[0].v[D_8021CA10[i].slot];
                    } else {
                        if (++D_8021CA10[i].slot >= D_8021CA08[0]->l[1].n)
                            D_8021CA10[i].slot = 0;
                        D_8021CA10[i].timer = D_8021CA08[0]->l[1].v[D_8021CA10[i].slot];
                    }
                }
                D_8021CA10[i].timer--;
            }
    }
    if (D_8021C9D1) {
        D_8021C9D8 += rand() % 10 + 25;
        func_0015DF10(0x12);
        if (D_8021C9D8 >= D_8021C744) {
            D_8021C9D8 = D_8021C744;
            D_8021C9D1 = 0;
            if (D_8021C9DD == TARGET_COUNT)
                D_8021C960 = D_8021C9D4 + 300;
        }
    }
    if (!D_8021C9D3 && D_8021C74C) {
        func_001B2670();
        func_0003fb94(&D_800EB1F0, 0x286);
        D_8021C9D3 = rand() % 24 + 32;
    } else
        D_8021C9D3--;
    node = D_8021CB28;
    while (node) {
        if (node->count >= 24) {
            if (node->duration > 0) {
                if (*D_8018F58C < D_8021C898) {
                    if (node->duration >= 29)
                        node->y += D_8021C8A0;
                    else if (node->duration >= 17)
                        node->y += D_8021C8A8;
                    else if (node->duration >= 7)
                        node->y += D_8021C8B0;
                    else
                        node->y += D_8021C8B8;
                } else {
                    if (node->duration >= 29)
                        node->y += D_8021C8C0;
                    else if (node->duration >= 17)
                        node->y += D_8021C8C8;
                    else if (node->duration >= 7)
                        node->y += D_8021C8D0;
                    else
                        node->y += D_8021C8D8;
                }
                if (node->x > D_8021C8E0)
                    node->x += D_8021C888;
                else if (node->x > D_8021C8E8)
                    node->x += D_8021C890;
                else if (node->x < D_8021C8F0)
                    node->x -= D_8021C888;
                else if (node->x < D_8021C8F8)
                    node->x -= D_8021C890;
                node->duration--;
            } else {
                if (++node->count >= 73) {
                    ParticleNode *removed = node, *previous = removed->previous, *next = removed->next;
                    if (next)
                        next->previous = previous;
                    if (D_8021CB28 == removed)
                        D_8021CB28 = next;
                    else
                        previous->next = node->next;
                    resource_free(removed);
                    node = next;
                    continue;
                }
            }
        } else
            node->count++;
        node = node->next;
    }
    if (D_8021C9B0) {
        if (D_8021C9B0 == 1) {
            if (func_001B46B8(30, 30, 80, 200, 640, 255, 255, 255, 200, 48))
                D_8021C9B0 = 2;
        } else if (D_8021C9B0 == 3) {
            D_8021C74C = 0;
            if (D_8021CA00[0]) {
                func_00052284(D_8021CA00[0]);
                if (D_8021CA00[1])
                    func_00052284(D_8021CA00[1]);
                D_8021CA00[0] = 0;
                D_8021CA00[1] = 0;
            }
            if (!D_8021CB28 && D_8021C7F8 >= 13) {
                D_8021C9B0 = 0;
                D_8021C9DE = 0;
                D_8021C7F8 = 0;
            } else
                D_8021C7F8++;
        }
    } else {
        if (D_8018F481 != 0x36)
            func_001B9120((u8 **)D_8021CA08);
        func_001B5EC4();
        D_8021C9B0 = 2;
        if (D_8018F481 != 0x36) {
            g_scenario_end_transform_eligible_count = scenario_end_prepare_fallen_transformations();
            if (g_scenario_end_transform_eligible_count)
                g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_SCAN;
            if (!g_scenario_end_transform_phase)
                g_scenario_end_active = 0;
        } else {
            g_scenario_end_active = 0;
            g_scenario_end_transform_phase = SCENARIO_END_TRANSFORM_PHASE_IDLE;
        }
    }
    scenario_end_revive_undead_units();
    if (g_scenario_end_transform_phase)
        scenario_end_update_fallen_transformations();
    if (D_8021C9D0) {
        if (*D_8018F58C < D_8021C900) {
            D_8018F58C[7] -= D_8021C908;
            D_8018F58C[10] -= D_8021C908;
        } else {
            D_8018F58C[7] -= D_8021C910;
            D_8018F58C[10] -= D_8021C910;
        }
        if (++D_8021C9D0 == 40)
            D_8021C9D0 = 0;
    }
}
