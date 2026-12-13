#include "game/boot_command_stream.h"
#include "game/ovl03_texture_frame.h"
#include "game/stage_site.h"
#include "game/texture_load_calls.h"

typedef float f32;

extern CombatDrawCommand *gTitleCardDisplayListCursor;
extern u16 D_801AC45C[6];
extern u16 D_801AC468[6];
extern u8 D_8018F56D;
extern u8 D_8018F520[];
extern s32 D_8018F568;
extern s8 D_8018F56C;
extern u16 D_801AC474[];
extern u16 D_801AC624[];
extern u8 D_8018F480;
extern u8 D_801AC4D0[];

#define EMIT_PAIR(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}

#define LOAD_FRAME_32(image) { \
    EMIT_PAIR(0xE7000000, 0); \
    EMIT_PAIR(0xFD900000, (u32)func_0000978C(0x0203C53E, (image), -10)); \
    EMIT_PAIR(0xF5900000, 0x07094250); \
    EMIT_PAIR(0xE6000000, 0); \
    EMIT_PAIR(0xF3000000, 0x071FF200); \
    EMIT_PAIR(0xE7000000, 0); \
    EMIT_PAIR(0xF5880800, 0x00094250); \
    EMIT_PAIR(0xF2000000, 0x0007C07C); \
}

void func_000f5450(void)
{
    EMIT_PAIR(0xE7000000, 0);
    EMIT_PAIR(0xFD100000, (u32)func_0000978C(0x0203C53E, 0x9E, -10));
    EMIT_PAIR(0xF5100100, 0x07017C50);
    EMIT_PAIR(0xE6000000, 0);
    EMIT_PAIR(0xF3000000, 0x073FF100);
    EMIT_PAIR(0xE7000000, 0);
    EMIT_PAIR(0xF5101100, 0x01017C50);
    EMIT_PAIR(0xF2000000, 0x0107C07C);
    EMIT_PAIR(0xFA000000, 0x80);
    {
        CombatDrawCommand *command = gTitleCardDisplayListCursor++;
        command->first = 0xF2000000 | (((D_801ABA58->frame * 4) & 0x7F) << 12);
        command->second = 0x01000000;
    }
}

void func_000F55CC(void)
{
    ovl03_draw_texture_frame(D_801AC45C, 0);
}

void func_000F57C4(void)
{
    ovl03_draw_texture_frame(D_801AC468, 1);
}

void func_000F59BC(void)
{
    s32 frame = D_8018F568;
    if (frame >= 12) {
        D_8018F520[0] &= ~2;
    }
    if (frame >= 46) {
        frame = 45;
        D_8018F56D = 0;
        D_8018F56C = 0;
        D_8018F520[0] &= ~4;
    }
    LOAD_FRAME_32(D_801AC474[frame]);
    EMIT_PAIR(0xFA000000, 0xB5A58300 | (u8)(D_801ABA58->opacity * 255.0f));
}

void func_000f5bc4(s32 site)
{
    u8 *texture;
    s32 image;
    s32 flags = g_stage_site_records[site - 1].flags & 6;
    image = 0xAC;
    if (flags == 2) {
        image = 0xAA;
    } else {
        image -= flags == 4;
    }
    texture = func_0000978C(0x0203C53E, image, -0xA);
    EMIT_PAIR(0xE7000000, 0);
    EMIT_PAIR(0xE3001001, 0x8000);
    EMIT_PAIR(0xFD500000, (u32)texture);
    EMIT_PAIR(0xF5500000, 0x07090230);
    EMIT_PAIR(0xE6000000, 0);
    EMIT_PAIR(0xF3000000, 0x0703F800);
    EMIT_PAIR(0xE7000000, 0);
    EMIT_PAIR(0xF5480200, 0x00090230);
    EMIT_PAIR(0xF2000000, 0x0001C03C);
    EMIT_PAIR(0xFD100000, (u32)(texture + 0x80));
    EMIT_PAIR(0xE8000000, 0);
    EMIT_PAIR(0xF5000100, 0x07000000);
    EMIT_PAIR(0xE6000000, 0);
    EMIT_PAIR(0xF0000000, 0x073FC000);
    EMIT_PAIR(0xE7000000, 0);
}

void func_000f5dcc(s32 index)
{
    s32 frame = D_8018F568;
    if ((D_8018F520[(index * 2 + 6) / 8] >> ((index * 2 + 6) & 7)) & 1) {
        if (frame >= 34) {
            D_8018F520[(index * 2 + 5) / 8] &= ~(1 << ((index * 2 + 5) & 7));
        }
        if (frame >= 66) {
            frame = 65;
            D_8018F520[(index * 2 + 6) / 8] &= ~(1 << ((index * 2 + 6) & 7));
            D_8018F56D = 0;
            D_8018F56C = 0;
        }
        LOAD_FRAME_32(D_801AC624[frame]);
        EMIT_PAIR(0xFA000000, 0xFFFF9700 | (u8)(D_801ABA58->opacity * 255.0f));
    }
}

void func_000f6064(void)
{
    CombatDrawCommand *command;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xE7000000;
    command->second = 0;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xF2000000 | (((D_801ABA58->frame >> 1) & 0x7F) << 12);
    command->second = 0x7C0FC;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xFA000000;
    command->second = (D_801ABA58->pad14E[9] << 24) | (D_801ABA58->pad14E[10] << 16) |
            (D_801ABA58->pad14E[11] << 8) | D_801ABA58->pad14E[12];
}

void func_000f6104(void)
{
    CombatDrawCommand *color;
    CombatDrawCommand *command;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xE7000000;
    command->second = 0;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xFA000000;
    color = command;
    color->second = (u8)(u32)(D_801ABA58->opacity * 255.0f);
}

void func_000f6198(void)
{
    CombatDrawCommand *command;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xE7000000;
    command->second = 0;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xF2000000 | (((D_801ABA58->frame >> 1) & 0x7F) << 12);
    command->second = 0;
}

void func_000f61f0(void)
{
    CombatDrawCommand *command = gTitleCardDisplayListCursor;
    Ovl03TextureState *state = D_801ABA58;
    gTitleCardDisplayListCursor = command + 1;
    command->first = 0xE7000000;
    gTitleCardDisplayListCursor = command + 2;
    command->second = 0;
    command[1].first = 0xFA000000;
    command[1].second = (state->pad14E[0] << 24) | (state->pad14E[1] << 16) | (state->pad14E[2] << 8) | 0xFF;
}

void func_000F6258(void)
{
    s32 index = (f32)(D_801ABA58->frame & 0x1FF) / 512.0f * 340.0f;
    D_8018F480 = 0;
    D_80197FA4(0x2093576, 5, D_801AC4D0[index]);
}
