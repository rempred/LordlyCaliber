/*
 * Animate map textures and select site images from control flags.
 * Supply frame sequences, color keyframes and terrain crossing tables
 * used by the map renderer and picking routines.
 */
#include "game/boot_command_stream.h"
#include "game/stage_map_options.h"
#include "game/ovl03_map_data.h"
#include "game/ovl03_texture_frame.h"
#include "game/stage_site.h"
#include "game/texture_load_calls.h"

typedef float f32;

typedef struct { u32 w0, w1; } Gfx;

/* The animation writes the first vertex color and copies it to the next vertex. */
static s16 s_vertexC0F8[6] = { 80, 70, -40, 0, 0, 0 };

Ovl03VertexColors D_801AC104 = {
    { 0, 0, 102, 255 },
    {
        { -80, 70, -40, 0, 0, 0, { 0, 0, 102, 255 } },
        { -80, -11, -40, 0, 0, 0, { 51, 25, 38, 255 } },
        { 80, -11, -40, 0, 0, 0, { 51, 25, 38, 255 } },
    },
};

Gfx D_801AC138[13] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xD7000000, 0x00000000 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0x01004008, (u32)s_vertexC0F8 },
    { 0x06000204, 0x00040600 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

f32 D_801AC1A0[4][4] = {
    { 25.22997f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 1.524317f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0125f, 0.0f },
    { 0.0f, -5.990179f, -102.0079f, 1.0f },
};

f32 D_801AC1E0[2][5][3] = {
    {
        { 0.0f, 0.0f, 0.0f },
        { 0.01f, 0.0f, 0.05f },
        { 0.0f, 0.2f, 0.4f },
        { 0.0f, 0.4f, 0.698f },
        { 0.149f, 0.498f, 1.0f },
    },
    {
        { 0.004f, 0.0f, 0.008f },
        { 0.1f, 0.0f, 0.25f },
        { 0.8f, 0.447f, 0.2f },
        { 1.0f, 0.6f, 0.0f },
        { 1.0f, 0.847f, 0.447f },
    },
};

f32 D_801AC258[5][3] = {
    { 0.0546875f, 0.09375f, 0.13671875f },
    { 0.23046875f, 0.171875f, 0.37109375f },
    { 0.65625f, 0.203125f, 0.06640625f },
    { 0.69921875f, 0.60546875f, 0.12109375f },
    { 0.90234375f, 0.875f, 0.6484375f },
};

f32 D_801AC294[5][3] = {
    { 0.01171875f, 0.01171875f, 0.0234375f },
    { 0.0234375f, 0.0234375f, 0.109375f },
    { 0.1875f, 0.01953125f, 0.0f },
    { 0.17578125f, 0.12109375f, 0.0f },
    { 0.6640625f, 0.64453125f, 0.5625f },
};

f32 D_801AC2D0[5][3] = {
    { 0.08984375f, 0.0625f, 0.10546875f },
    { 0.21875f, 0.1875f, 0.2890625f },
    { 0.62109375f, 0.3671875f, 0.2890625f },
    { 0.69921875f, 0.60546875f, 0.12109375f },
    { 0.78125f, 0.78125f, 0.703125f },
};

f32 D_801AC30C[5][3] = {
    { 0.12109375f, 0.10546875f, 0.1640625f },
    { 0.37109375f, 0.35546875f, 0.4140625f },
    { 0.99609375f, 0.99609375f, 0.99609375f },
    { 0.99609375f, 0.99609375f, 0.99609375f },
    { 0.99609375f, 0.99609375f, 0.99609375f },
};

u16 D_801AC348[6] = { 0, 650, 1300, 2150, 2800, 0 };

u16 D_801AC354[6] = { 0, 650, 1300, 2150, 2800, 0 };

u8 D_801AC360[2][2][3][4] = {
    {
        { { 2, 1, 0, 255 }, { 2, 255, 255, 255 }, { 255, 255, 255, 255 } },
        { { 3, 2, 1, 0 }, { 3, 2, 255, 255 }, { 3, 4, 255, 255 } },
    },
    {
        { { 2, 1, 255, 255 }, { 2, 3, 255, 255 }, { 2, 3, 4, 5 } },
        { { 255, 255, 255, 255 }, { 3, 255, 255, 255 }, { 3, 4, 5, 255 } },
    },
};

u8 D_801AC390[2][2][3][4] = {
    {
        { { 2, 5, 0, 255 }, { 0, 255, 255, 255 }, { 255, 255, 255, 255 } },
        { { 5, 2, 5, 0 }, { 5, 0, 255, 255 }, { 4, 0, 255, 255 } },
    },
    {
        { { 2, 0, 255, 255 }, { 5, 0, 255, 255 }, { 5, 4, 5, 0 } },
        { { 255, 255, 255, 255 }, { 0, 255, 255, 255 }, { 4, 5, 0, 255 } },
    },
};

u8 D_801AC3C0[2][3][4] = {
    { { 3, 2, 1, 0 }, { 3, 2, 255, 255 }, { 3, 4, 255, 255 } },
    { { 2, 1, 255, 255 }, { 2, 3, 255, 255 }, { 2, 3, 4, 5 } },
};

u8 D_801AC3D8[2][3][4] = {
    { { 5, 2, 5, 0 }, { 5, 0, 255, 255 }, { 4, 0, 255, 255 } },
    { { 2, 0, 255, 255 }, { 5, 0, 255, 255 }, { 5, 4, 5, 0 } },
};

u8 D_801AC3F0[2][3][2][4] = {
    {
        { { 3, 2, 1, 0 }, { 3, 2, 1, 255 } },
        { { 3, 2, 255, 255 }, { 3, 255, 255, 255 } },
        { { 3, 4, 255, 255 }, { 255, 255, 255, 255 } },
    },
    {
        { { 255, 255, 255, 255 }, { 2, 1, 255, 255 } },
        { { 2, 255, 255, 255 }, { 2, 3, 255, 255 } },
        { { 2, 3, 4, 255 }, { 2, 3, 4, 5 } },
    },
};

u8 D_801AC420[2][3][2][4] = {
    {
        { { 5, 2, 5, 0 }, { 5, 2, 0, 255 } },
        { { 5, 0, 255, 255 }, { 0, 255, 255, 255 } },
        { { 4, 0, 255, 255 }, { 255, 255, 255, 255 } },
    },
    {
        { { 255, 255, 255, 255 }, { 2, 0, 255, 255 } },
        { { 0, 255, 255, 255 }, { 5, 0, 255, 255 } },
        { { 5, 4, 0, 255 }, { 5, 4, 5, 0 } },
    },
};

Ovl03Crossing D_801AC450[6] = {
    { 255, 0 },
    { 255, 1 },
    { 0, 0 },
    { 0, 1 },
    { 1, 0 },
    { 1, 1 },
};

static u16 D_801AC45C[6] = { 150, 151, 152, 153, 152, 151 };

static u16 D_801AC468[6] = { 154, 155, 156, 157, 156, 155 };

static u16 D_801AC474[46] = {
    159, 159, 159, 159, 159, 159, 159, 160, 160, 160,
    161, 161, 161, 162, 162, 162, 162, 163, 163, 163,
    163, 164, 164, 164, 164, 165, 165, 165, 165, 166,
    166, 166, 166, 167, 167, 167, 167, 167, 167, 167,
    167, 167, 167, 167, 167, 167,
};

static u8 D_801AC4D0[340] = {
    0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6,
    6, 7, 7, 7, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3,
    2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4,
    4, 4, 6, 6, 6, 6, 7, 7, 7, 7, 0, 0, 0, 1, 1, 1, 2, 2, 2, 2,
    2, 1, 1, 1, 1, 0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4,
    5, 5, 5, 6, 6, 6, 7, 7, 7, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
    2, 3, 3, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3,
    3, 3, 3, 4, 4, 4, 4, 6, 6, 6, 6, 7, 7, 7, 7, 0, 0, 0, 1, 1,
    1, 2, 2, 2, 2, 2, 1, 1, 1, 1, 0, 0, 0, 1, 1, 1, 2, 2, 2, 3,
    3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6, 7, 7, 7, 0, 0, 0, 0, 1, 1,
    1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1,
    2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 6, 6, 6, 6, 7, 7, 7, 7,
    0, 0, 0, 1, 1, 1, 2, 2, 2, 2, 2, 1, 1, 1, 1, 0, 0, 0, 1, 1,
    1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6, 7, 7, 7, 0,
    0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 2, 2, 2, 2, 1,
    1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 6, 6, 6,
    6, 7, 7, 7, 7, 0, 0, 0, 1, 1, 1, 2, 2, 2, 2, 2, 1, 1, 1, 1,
};

static u16 D_801AC624[66] = {
    168, 168, 168, 168, 169, 169, 169, 168, 168, 168,
    169, 169, 169, 168, 168, 168, 169, 169, 169, 168,
    168, 168, 169, 169, 169, 159, 159, 159, 160, 160,
    160, 161, 161, 161, 162, 162, 162, 162, 163, 163,
    163, 163, 164, 164, 164, 164, 165, 165, 165, 165,
    166, 166, 166, 166, 167, 167, 167, 167, 167, 167,
    167, 167, 167, 167, 167, 167,
};

extern CombatDrawCommand *gTitleCardDisplayListCursor;

#define EMIT_PAIR(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}

#define LOAD_FRAME_32(image) { \
    EMIT_PAIR(0xE7000000, 0); \
    EMIT_PAIR(0xFD900000, (u32)boot_command_stream_dispatch(0x0203C53E, (image), -10)); \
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
    EMIT_PAIR(0xFD100000, (u32)boot_command_stream_dispatch(0x0203C53E, 0x9E, -10));
    EMIT_PAIR(0xF5100100, 0x07017C50);
    EMIT_PAIR(0xE6000000, 0);
    EMIT_PAIR(0xF3000000, 0x073FF100);
    EMIT_PAIR(0xE7000000, 0);
    EMIT_PAIR(0xF5101100, 0x01017C50);
    EMIT_PAIR(0xF2000000, 0x0107C07C);
    EMIT_PAIR(0xFA000000, 0x80);
    {
        CombatDrawCommand *command = gTitleCardDisplayListCursor++;
        command->first = 0xF2000000 | (((OVL03_TEXTURE_STATE->frame * 4) & 0x7F) << 12);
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
        *MAP_OPTIONS &= ~2;
    }
    if (frame >= 46) {
        frame = 45;
        D_8018F56D = 0;
        D_8018F56C = 0;
        *MAP_OPTIONS &= ~4;
    }
    LOAD_FRAME_32(D_801AC474[frame]);
    EMIT_PAIR(0xFA000000, 0xB5A58300 | (u8)(OVL03_TEXTURE_STATE->opacity * 255.0f));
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
    texture = boot_command_stream_dispatch(0x0203C53E, image, -0xA);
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
    if ((MAP_OPTIONS[(index * 2 + 6) / 8] >> ((index * 2 + 6) & 7)) & 1) {
        if (frame >= 34) {
            MAP_OPTIONS[(index * 2 + 5) / 8] &= ~(1 << ((index * 2 + 5) & 7));
        }
        if (frame >= 66) {
            frame = 65;
            MAP_OPTIONS[(index * 2 + 6) / 8] &= ~(1 << ((index * 2 + 6) & 7));
            D_8018F56D = 0;
            D_8018F56C = 0;
        }
        LOAD_FRAME_32(D_801AC624[frame]);
        EMIT_PAIR(0xFA000000, 0xFFFF9700 | (u8)(OVL03_TEXTURE_STATE->opacity * 255.0f));
    }
}

void func_000f6064(void)
{
    CombatDrawCommand *command;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xE7000000;
    command->second = 0;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xF2000000 | (((OVL03_TEXTURE_STATE->frame >> 1) & 0x7F) << 12);
    command->second = 0x7C0FC;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xFA000000;
    command->second = (OVL03_TEXTURE_STATE->pad14E[9] << 24) | (OVL03_TEXTURE_STATE->pad14E[10] << 16) |
            (OVL03_TEXTURE_STATE->pad14E[11] << 8) | OVL03_TEXTURE_STATE->pad14E[12];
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
    color->second = (u8)(u32)(OVL03_TEXTURE_STATE->opacity * 255.0f);
}

void func_000f6198(void)
{
    CombatDrawCommand *command;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xE7000000;
    command->second = 0;
    command = gTitleCardDisplayListCursor++;
    command->first = 0xF2000000 | (((OVL03_TEXTURE_STATE->frame >> 1) & 0x7F) << 12);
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
    s32 index = (f32)(OVL03_TEXTURE_STATE->frame & 0x1FF) / 512.0f * 340.0f;
    D_8018F480 = 0;
    func_000E4D24(0x2093576, 5, D_801AC4D0[index]);
}
