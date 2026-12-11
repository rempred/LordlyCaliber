#include "game/descriptor_15_animation_calls.h"
#include "game/descriptor_15_image_state.h"
#include "game/sound_channel_services.h"

extern s32 D_801BA6EC, D_801BA6F0;
extern u8 D_801BA6E0, D_801BA70C, D_801BA6E1;
extern u16 D_800E8100;
extern SoundChannel g_bgm_sound_channel;
void func_0003fd74(SoundChannel *ch, s32 duration);
s32 func_00046694(s32 flags);
void func_001CF588(void);
void func_001D9338(void);
void guScaleF(float matrix[4][4], float x, float y, float z);
void guMtxCatF(float a[4][4], float b[4][4], float out[4][4]);

static inline void reduce_opacity(void)
{
    Descriptor15ImageState *scene = D_801B848C;
    scene->field1114 -= 32;
    if (scene->field1114 < 0) scene->field1114 = 0;
}

static inline void draw_animation(Descriptor15Animation *animation)
{
    float matrix[4][4];
    func_001CFE68(animation->resources.frame, (CurveInput *)animation->resources.set, animation->resources.transforms);
    guScaleF(matrix, D_801B848C->field1118, D_801B848C->field1118, D_801B848C->field1118);
    guMtxCatF(matrix, animation->root.matrix, matrix);
    func_001D013C(matrix, animation->resources.set, (MtxCE *)animation->resources.transforms);
}

s32 func_001DA180(void)
{
    Descriptor15ImageState *scene;
    Descriptor15Animation *current;
    s32 last;
    switch (D_801BA6EC) {
    case 0:
        D_801BA6E0 = 1;
        D_801BA6F0 = 0;
        D_801BA6EC++;
        break;
    case 2:
        if (++D_801BA6F0 == 91) {
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        break;
    case 3:
        D_801BA6EC++;
        break;
    case 4:
        if (D_801B848C->field1114 == 0) {
            D_801BA6E0 = 0;
            D_801BA6F0 = 0;
            D_801B848C->field1114 = 0;
            D_801BA6EC++;
        }
        reduce_opacity();
        break;
    case 5:
        D_801BA70C = 1;
        D_801BA6F0 = 0;
        D_801BA6EC++;
        break;
    case 1:
    case 6:
        scene = D_801B848C;
        if (scene->field1114 == 255) {
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        scene->field1114 += 32;
        if (scene->field1114 > 255) scene->field1114 = 255;
        break;
    case 7:
        if (++D_801BA6F0 == 181) {
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        break;
    case 8:
        D_801BA6EC++;
        break;
    case 9:
        if (D_801B848C->field1114 == 0) {
            D_801BA70C = 0;
            D_801BA6F0 = 0;
            D_801B848C->field1114 = 255;
            D_801BA6EC++;
        }
        reduce_opacity();
        break;
    case 10:
        D_801BA6E1 = 1;
        D_801BA6EC++;
        break;
    case 11:
        draw_animation(D_801B8490);
        current = D_801B8490;
        if (++current->resources.frame == 50) func_0003fb94(&g_bgm_sound_channel, 52);
        {
            s32 frame;
            SkelCE *set;
            set = D_801B8490->resources.set;
            frame = current->resources.frame;
            last = *(s32 *)set;
            if (frame >= last) {
                current->resources.frame = last;
                D_801BA6EC++;
            }
        }
        break;
    case 12:
        if (++D_801BA6F0 == 9) {
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        break;
    case 13:
        func_001D9338();
        if (++D_801BA6F0 == 65) D_801BA6EC++;
        {
            Descriptor15ImageState *state = D_801B848C;
            state->field1116 = (u16)D_801B848C->field1116 + 32;
            if (state->field1116 > 255) state->field1116 = 255;
        }
        break;
    case 14:
        if (D_801B848C->field1114 == 0) {
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        reduce_opacity();
        break;
    case 15:
        if (++D_801BA6F0 != 1) {
            func_001CF588();
            D_801BA6E1 = 0;
            D_801BA6F0 = 0;
            D_801BA6EC++;
        }
        break;
    case 16:
        if (++D_801BA6F0 == 4) return 1;
        break;
    }
    if (func_00046694(2)) {
        if ((u32)(D_801BA6EC - 11) < 3 && D_800E8100) {
            func_0003fd74(&g_bgm_sound_channel, 10);
            D_801BA6EC = 14;
        }
    }
    return 0;
}

