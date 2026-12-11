#include "game/scenario_1b_scene.h"
#include "common/matrix_float.h"
#include "game/combat_draw_commands.h"
#include "game/sound_channel_services.h"

typedef float Matrix[4][4];
typedef struct {
    void *field00, *field04;
    u8 (*matrices)[64];
} DrawFrame;
extern DrawFrame *g_active_frame_buffers;
extern u16 D_800C4BE4;
extern u8 D_8021C230[], D_8021C518[], D_8021C568[], D_8021C698[];
extern u8 D_8021C298[][80], D_8021C790[][12];
extern float D_8021C750[];
extern const double D_8021C918, D_8021C920;
extern SoundChannel D_800EB240;
void func_000225d0(void *, float, float, float, float, float, float, float);
void guTranslateF(Matrix, float, float, float);
void guScaleF(Matrix, float, float, float);
void guMtxCatF(Matrix, Matrix, Matrix);
void guMtxF2L(Matrix, void *);
void func_001B45CC(u8 *);
s32 rand(void);

#define PAIR COMBAT_DRAW_PAIR
#define MATRIX g_active_frame_buffers->matrices[D_800C4BE4]
#define USE_MATRIX(op) PAIR(op, (u32)g_active_frame_buffers->matrices[D_800C4BE4++] - 0x80000000U)

void func_001B3ED8(void)
{
    Matrix model, translate, rotate, scale;
    ParticleNode *node;
    func_000225d0(MATRIX, -160, 160, -120, 120, -100, 100, 1);
    node = D_8021CB28;
    USE_MATRIX(0xDA380007);
    PAIR(0xDE000000, (u32)D_8021C230);
    for (; node; node = node->next) {
        if (node->duration >= 0) {
            if (node->duration) {
                guTranslateF(model, node->x, node->y, 0);
                guScaleF(scale, 2.2f, 2.2f, 1);
                guMtxCatF(scale, model, model);
                guMtxF2L(model, MATRIX);
                USE_MATRIX(0xDA380003);
                PAIR(0x0100500A, (u32)D_8021C518);
                PAIR(0xFA000000, 0xFFFFFFFF);
                PAIR(0xDE000000, (u32)D_8021C568);
            } else {
                func_0003fb94(&D_800EB240, 0x287);
                func_001B45CC(D_8021C790[(node->first[0] & 15) >> 1]);
                guTranslateF(model, node->x, node->y, 0);
                guMtxF2L(model, MATRIX);
                USE_MATRIX(0xDA380003);
                PAIR(0xFA000000, 0xFFFFFFFF);
                PAIR(0xDE000000, (u32)D_8021C698);
                node->duration = -1;
            }
        } else {
            u8 first_index = rand() % 56;
            u8 second_index = rand() % 56;
            float angle = 0;
            s32 part;
            for (part = 0; part < 56; part++, angle += 6.0f) {
                s32 age, alpha = 255;
                u8 vertex;
                guTranslateF(model, node->x, node->y, 0);
                {
                    float offset;
                    age = node->count - 56;
                    age += (node->first[part] & 0xF0) >> 3;
                    if (age > 0) {
                        alpha -= age * 16;
                        if (alpha < 0)
                            alpha = 0;
                        offset = (age + 16) * D_8021C918;
                        guTranslateF(translate, 0, -offset, 0);
                        guMtxCatF(translate, model, model);
                    } else if (age >= -15) {
                        offset = (age + 16) * D_8021C920;
                        guTranslateF(translate, 0, -offset, 0);
                        guMtxCatF(translate, model, model);
                    }
                }
                func_00028900(rotate, angle, 0, 0, 1);
                guMtxCatF(rotate, model, model);
                guTranslateF(translate, node->count * D_8021C750[node->second[part] & 15], 0, 0);
                guMtxCatF(translate, model, model);
                guScaleF(scale, 1.7f, 1.7f, 1);
                guMtxCatF(scale, model, model);
                guMtxF2L(model, MATRIX);
                USE_MATRIX(0xDA380003);
                if (part == first_index || part == second_index)
                    vertex = rand() % 9;
                else
                    vertex = node->first[part] & 15;
                PAIR(0x0100500A, (u32)D_8021C298[vertex]);
                PAIR(0xFA000000, 0xFFFFFF00 | alpha);
                PAIR(0xDE000000, (u32)D_8021C568);
            }
        }
    }
}
