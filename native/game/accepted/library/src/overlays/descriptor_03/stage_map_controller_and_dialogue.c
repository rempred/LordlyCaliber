/*
 * Manage the stage map's camera, child scene and resource slots.
 * Run the map update and draw callbacks, route exit commands and open
 * or query dialogue windows for map scripts.
 */
#include "common/bcopy.h"
#include "game/stage_map_camera_pointer.h"
#include "game/stage_map_options.h"
#include "game/stage_map_resources.h"
#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/combat_draw_commands.h"
#include "game/ovl03_blk58.h"
#include "game/ovl03_map_callbacks.h"
#include "game/ovl03_map_data.h"
#include "game/ovl04_window_records.h"
#include "game/ovl08_camera.h"
#include "game/stage_map_dialog_calls.h"
#include "game/stage_map_draw.h"

typedef struct {
    float parameters[8];
    u32 cameraBlockTail[14];
} CameraBlock;

typedef struct {
    s16 slot;
    u8 pad02[3], field05, field06, field07;
    float x, y, field10, scale;
    u8 flags, pad19[9];
    s16 displacement, angle;
    u8 alpha;
} MapControl;

typedef struct {
    s32 m[4][4];
} MtxEB;

typedef struct {
    u32 pad00[2];
    MtxEB *matrices;
} RingMatrixPool;

static MtxEB D_801AD2D0;
static MtxEB D_801AD310;
static MtxEB D_801AD350[8];

extern Scene D_800E7A30;
extern u8 D_800E91D0[];

/* The first eight words and the tail are copied as a single camera block. */
static CameraBlock D_801AB7F0 = {
    { 47.0f, 1.3333334f, 1.0f, 160.0f, 2.0f, 0.0f, 3.0f, 20.0f },
    { 0, 0, 0, 0, 0x3F800000, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
};

static u8 D_801AB848 = 0;

static s32 D_801AB84C = 0;

/* The map control and scene pointers share the boot workspace. */
void *D_801AB850 = D_800E91D0;

#define MAP_CONTROL ((MapControl *)D_801AB850)

static u32 s_padB854[1] = { 0 };

static Ovl03Vertex s_verticesB858[6] = {
    { 0, 10, 0, 0, 432, -16, { 255, 255, 255, 255 } },
    { 8, -6, 0, 0, 880, 816, { 180, 180, 128, 255 } },
    { 8, -10, 0, 0, 880, 944, { 150, 150, 64, 255 } },
    { 0, -1, 0, 0, 432, 560, { 180, 180, 0, 255 } },
    { -8, -10, 0, 0, -16, 944, { 150, 150, 0, 255 } },
    { -8, -6, 0, 0, -16, 816, { 180, 180, 0, 255 } },
};

extern const CombatDrawCommand D_801869C8[];

static CombatDrawCommand D_801AB8B8[12] = {
    { 0xDE000000, (u32)D_801869C8 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00200004 },
    { 0xD7000000, 0x80008000 },
    { 0xFA000000, 0xFFFFFFFF },
    { 0xE200001C, 0x00442048 },
    { 0xDA380007, 0x001AD290 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_801AB918[5] = {
    { 0x0100600C, (u32)s_verticesB858 },
    { 0x06000204, 0x00000406 },
    { 0x06000608, 0x0000080A },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

static s16 D_801AB940[8][2] = {
    { 0, 99 },
    { 131, 99 },
    { 131, 0 },
    { 131, -99 },
    { 0, -99 },
    { -136, -99 },
    { -136, 0 },
    { -136, 99 },
};

typedef struct { float parameters[20]; s32 width, height; } ViewBlock;

ViewBlock D_801AB960 = {
    {
        47.0f, 1.3333334f, 1.0f, 160.0f, 2.0f,
        0.0f, 10.0f, -20.0f, 10.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
    },
    32, 32,
};

CombatDrawCommand D_801AB9B8[17] = {
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xD7000002, 0x80008000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3001001, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3001201, 0x00002000 },
    { 0xE2001E01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE200001C, 0x00504340 },
    { 0xFCFF99FF, 0xFF31FEFF },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

Ovl03Lights D_801ABA40 = {
    { 76, 76, 76, 0 },
    { 76, 76, 76, 0 },
    { 255, 255, 255, 0 },
    { 255, 255, 255, 0 },
    { 66, 66, 66, 0 },
};

static u32 s_padBA54[1] = { 0 };

void *D_801ABA58 = D_800E91D0;

static float s_floatsBA5C[4] = { 0.0f, 0.0f, 10.0f, 10.0f };

float D_801ABA6C = -0.24f;

u16 D_801ABA70[8][2] = {
    { 912, 964 },
    { 883, 942 },
    { 883, 960 },
    { 905, 955 },
    { 868, 950 },
    { 897, 962 },
    { 900, 978 },
    { 850, 945 },
};

u32 D_801ABA90 = 0;

u32 D_801ABA94 = 0;

static Ovl03Vertex s_verticesBA98[4] = {
    { -38, 0, -38, 0, 0, 0, { 220, 220, 220, 255 } },
    { 38, 0, -38, 0, 4096, 0, { 220, 220, 220, 255 } },
    { 38, 0, 38, 0, 4096, 8192, { 255, 255, 255, 255 } },
    { -38, 0, 38, 0, 0, 8192, { 255, 255, 255, 255 } },
};

CombatDrawCommand D_801ABAD8[13] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000002, 0xE000E000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xFC127E24, 0xFFFFF9FC },
    { 0x01004008, (u32)s_verticesBA98 },
    { 0x06000402, 0x00000604 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

static Ovl03Vertex s_verticesBB40[4] = {
    { -38, 0, -38, 0, 0, 0, { 0, 127, 0, 255 } },
    { 38, 0, -38, 0, 4096, 0, { 0, 127, 0, 255 } },
    { 38, 0, 38, 0, 4096, 8192, { 0, 127, 0, 255 } },
    { -38, 0, 38, 0, 0, 8192, { 0, 127, 0, 255 } },
};

Ovl03Vertex D_801ABB80[13] = {
    { 0, 0, 0, 0, -31, -15, { 0, 127, 0, 255 } },
    { 4, 0, 0, 0, 992, -15, { 0, 127, 0, 255 } },
    { 8, 0, 0, 0, 2016, -15, { 0, 127, 0, 255 } },
    { 0, 0, 4, 0, -31, 1008, { 0, 127, 0, 255 } },
    { 4, 0, 4, 0, 992, 1008, { 0, 127, 0, 255 } },
    { 8, 0, 4, 0, 2016, 1008, { 0, 127, 0, 255 } },
    { 0, 0, 8, 0, -31, 2032, { 0, 127, 0, 255 } },
    { 4, 0, 8, 0, 992, 2032, { 0, 127, 0, 255 } },
    { 8, 0, 8, 0, 2016, 2032, { 0, 127, 0, 255 } },
    { 2, 0, 2, 0, 480, 496, { 0, 127, 0, 255 } },
    { 6, 0, 2, 0, 1504, 496, { 0, 127, 0, 255 } },
    { 2, 0, 6, 0, 480, 1520, { 0, 127, 0, 255 } },
    { 6, 0, 6, 0, 1504, 1520, { 0, 127, 0, 255 } },
};

CombatDrawCommand D_801ABC50[12] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000002, 0xE000E000 },
    { 0xD9000000, 0x00220404 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xFC127E24, 0xFFFFF9FC },
    { 0x01004008, (u32)s_verticesBB40 },
    { 0x06000402, 0x00000604 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

CombatDrawCommand D_801ABCB0[10] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00230404 },
    { 0xD7000002, 0xFFFFFFFF },
    { 0xE200001C, 0xCB024000 },
    { 0xFC127E24, 0xFFFFF9FC },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

static Ovl03Lights s_lightsBD00 = {
    { 8, 8, 8, 0 },
    { 8, 8, 8, 0 },
    { 16, 16, 16, 0 },
    { 16, 16, 16, 0 },
    { 0, -10, 5, 0 },
};

static u32 s_padBD14[1] = { 0 };

static Ovl03Vertex s_verticesBD18[4] = {
    { -20, 0, -20, 0, 0, 0, { 183, 73, 183, 255 } },
    { 20, 0, -20, 0, 2048, 0, { 73, 73, 183, 255 } },
    { 20, 0, 20, 0, 2048, 2048, { 73, 73, 73, 255 } },
    { -20, 0, 20, 0, 0, 2048, { 183, 73, 73, 255 } },
};

CombatDrawCommand D_801ABD58[16] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDB020000, 0x00000018 },
    { 0xDC08060A, (u32)s_lightsBD00.col },
    { 0xDC08090A, (u32)&s_lightsBD00 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xD7000002, 0x80008000 },
    { 0xE200001C, 0x005041C8 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0x01004008, (u32)s_verticesBD18 },
    { 0x06000402, 0x00000604 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

extern s32 D_8018F590;
extern u8 D_8018F53C;
extern u8 D_8018F53D;
extern u8 D_8018F53E;
extern u8 D_801936E0;
extern u32 D_8018F530;
extern u32 D_8018F534;
extern u32 D_8018F538;
extern float D_8018F578;
extern float D_8018F57C;
extern float D_8018F580;
extern s16 D_800E7A36;
extern s16 D_800E7A38;
extern s16 D_800E7A3A;
extern s16 D_800E7A3C;
extern u8 g_scenario_resource_containers[];
extern s32 D_801F0DE0;
extern u8 **D_800C4BE0;
extern u8 D_80196AEE[];
extern u8 D_801971E4[];
extern u8 D_800E7A32;
extern u16 D_800E810E;
extern u16 D_800C4C26;
extern u8 D_8019EE48;
extern const CombatDrawCommand D_80186BD0[];
extern const CombatDrawCommand D_80186D90[];
extern MtxEB D_801AD290;
extern RingMatrixPool *g_active_frame_buffers;
extern u16 gCardMatrixCount;

extern void *resource_alloc(u32 size);
extern s32 func_000077D4(void);
extern s32 func_0000785C(void);
extern s32 func_0000745C(u16 flags, void *setup, s16 x, s16 y, s16 right, s16 bottom, u16 depth);
extern void func_00101DDC(void);
extern void func_001496F0(void);
extern void func_001BAE48(void);
extern void func_001C3E0C(void);
extern s32 func_000f7d80(s32 slot, u8 mode);
s32 func_00102FA0(void);
void func_001C3300(void);
void func_001BA140(void);
void func_00008A74(s16 a, s16 b, s16 c, s16 d);
void func_00104D74(void *camera);
void scenario_end_draw_particle_bursts(void);
void func_0017841C(void);
void func_001A4020(void);
void func_001A3768(void);
extern void func_00019e10(void);
extern void func_001BADD0(void);
extern void boot_resource_probe_dispatch_prepare(s32 id);
extern s32 ui_set_scroll_window(s32 callback, s16 x, s16 y, s16 height, u16 flags);
void func_0004c7d4(s32 w, s32 h, s32 x0, s32 y0, s32 x1, s32 y1);
void func_000e48f0(void);
void func_000225d0(void *, float, float, float, float, float, float, float);
void guScale(MtxEB *m, f32 x, f32 y, f32 z);
void guRotate(void *, float, float, float, float);
void guTranslate(MtxEB *m, f32 x, f32 y, f32 z);
void func_00028740(void *, void *, void *);

static void func_000ecbe0(u32 d);
static void func_000ecc4c(u32 d);
static void func_000eccb8(u32 d);
static void func_000ecd24(s32 x, s32 y);
static void func_000ecdf8(void);
static void func_000ecf94(void);
static void func_000ed0a0(void);
static u8 func_000ed414(u8 mode, f32 y);

void func_000ebbb0(int slot)
{
    u8 *pixels;
    s32 i;
    s32 image;
    D_800E7A30.update = func_000ec33c;
    D_800E7A30.draw = func_000ec598;
    D_800E7A30.exit = func_000ec6d4;
    D_800E7A30.size = 0x28;
    D_800E7A30.data = 0;
    D_800E7A30.flags2 |= 8;
    D_800E7A30.flags3 |= 0xD;
    D_800E7A30.flags |= 0x200;
    D_800E7A30.unk0E += 10;
    bzero(D_800E91D0, 0x28);
    D_801AB84C = 0;
    D_801AB848 = 0;
    D_8018F590 = 0;
    D_8018F53C = 0;
    D_8018F53D = 0;
    D_8018F53E = 0;
    D_8018F530 = 0x10000;
    D_8018F534 = 0x10000;
    D_8018F538 = 0x10000;
    D_8018F560 = 0;
    D_8018F564 = 0;
    D_8018F565 = 0;
    D_8018F568 = 0;
    D_8018F56C = 0;
    D_8018F56D = 0;
    MAP_CONTROL->slot = slot;
    MAP_CONTROL->x = 160.0f;
    MAP_CONTROL->y = 120.0f;
    MAP_CONTROL->scale = 256.0f;
    D_8018F58C = resource_alloc(sizeof(CameraBlock));
    D_800E7A30.unk89 = func_000077D4();
    D_800E7A30.slotsA[D_800E7A30.unk89] = D_8018F58C;
    *((CameraBlock *)D_8018F58C) = D_801AB7F0;
    D_800E7A30.unk89 = func_0000745C(0xC000, func_000ED530, D_800E7A30.x, D_800E7A30.y,
        D_800E7A30.x2, D_800E7A30.y2, (u16)(D_800E7A30.unk0E - 3));
    g_state_slot_records[D_800E7A30.unk89].unk88 = g_map_resources[D_800E7A30.unk88].code;
    g_state_slot_records[D_800E7A30.unk89].unk8A = slot;
    g_state_slot_records[D_800E7A30.unk89].unk8B = 0;
    D_8018F578 = D_8018F810[g_state_slot_records[D_800E7A30.unk89].unk88].scale * 78.20006f;
    D_8018F57C = D_8018F810[g_state_slot_records[D_800E7A30.unk89].unk88].scale * 92.0f;
    D_8018F580 = D_8018F57C / D_8018F578;
    D_800E7A30.unk90[1] = func_0000785C();
    image = g_map_resources[D_800E7A30.unk88].images[0];
    if (image >= 0) D_800E7A30.slotsB[D_800E7A30.unk90[1]] = boot_command_stream_dispatch(0x02091E8C, -4, image);
    else D_800E7A30.slotsB[D_800E7A30.unk90[1]] = 0;
    image = g_map_resources[D_800E7A30.unk88].images[1];
    if (image >= 0) {
        D_800E7A30.unk90[2] = func_0000785C();
        D_800E7A30.slotsB[D_800E7A30.unk90[2]] = boot_command_stream_dispatch(0x020712EA, image, -3, 0);
        D_800E7A30.unk90[3] = func_0000785C();
        D_800E7A30.slotsB[D_800E7A30.unk90[3]] = boot_command_stream_dispatch(0x020712EA, image, -4, 1);
    } else {
        D_800E7A30.unk90[2] = func_0000785C();
        {
            s32 storageSlot = func_000077D4();
            pixels = resource_alloc(0x10000);
            D_800E7A30.slotsB[D_800E7A30.unk90[2]] = pixels;
            D_800E7A30.slotsA[storageSlot] = pixels;
        }
        for (i = 0; i < 0x10000; i++) *pixels++ = 4;
        D_800E7A30.unk90[3] = func_0000785C();
        {
            s32 storageSlot = func_000077D4();
            pixels = resource_alloc(0x1000);
            D_800E7A30.slotsB[D_800E7A30.unk90[3]] = pixels;
            D_800E7A30.slotsA[storageSlot] = pixels;
        }
        for (i = 0; i < 0x1000; i++) *pixels++ = 4;
    }
    D_800E7A30.unk95 = func_0000785C();
    image = g_map_resources[D_800E7A30.unk88].overlay;
    if (image >= 0) D_800E7A30.slotsB[D_800E7A30.unk95] = boot_command_stream_dispatch(0x02092506, -4, image);
    else D_800E7A30.slotsB[D_800E7A30.unk95] = 0;
    D_800E7A30.unk96 = func_0000785C();
    image = g_map_resources[D_800E7A30.unk88].resource;
    if (image >= 0) D_800E7A30.slotsB[D_800E7A30.unk96] = boot_command_stream_dispatch(0x021B35B2, 0, -4, image);
    else D_800E7A30.slotsB[D_800E7A30.unk96] = 0;
    func_00101DDC();
    func_001496F0();
    func_000ecdf8();
    boot_command_stream_dispatch(0x0218E9B4, 0, -6);
    boot_command_stream_dispatch(0x0218E9B4, 1, -6);
    boot_command_stream_dispatch(0x0218E9B4, 2, -6);
    boot_command_stream_dispatch(0x0218E9B4, 3, -6);
    boot_command_stream_dispatch(0x0218E9B4, 4, -6);
    boot_command_stream_dispatch(0x0218E9B4, 5, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x14, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x15, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x16, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x17, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x19, -6);
    boot_command_stream_dispatch(0x0218E9B4, 0x1A, -6);
    if (D_801936E0) {
        func_001BAE48();
        func_001C3E0C();
    }
    func_000f7d80(slot, 6);
}

void func_000ec33c(int slot) {
    s32 i;
    MAP_CONTROL->field06 = D_800C4BE0[0][2];
    MAP_CONTROL->field07 = D_800C4BE0[0][3];
    for (i = 0; i < 4; i++) {
        D_80196AEE[i] = D_800C4BE0[i][2];
        D_801971E4[i] = D_800C4BE0[i][3];
    }
    D_8018F58C = ((CamF63 **)g_scenario_resource_containers)[g_scenario_resource_containers[0x30] - 10];
    if (!(g_state_slot_records[g_scenario_resource_containers[0x29]].flags & 0x1000) && !(D_800E7A30.flags & 0x1000)) {
        g_state_slot_records[g_scenario_resource_containers[0x29]].x = D_800E7A36;
        g_state_slot_records[g_scenario_resource_containers[0x29]].y = D_800E7A38;
        g_state_slot_records[g_scenario_resource_containers[0x29]].x2 = D_800E7A3A;
        g_state_slot_records[g_scenario_resource_containers[0x29]].y2 = D_800E7A3C;
    }
    if (D_801936E0 != 0) {
        func_001C3300();
    }
    MAP_CONTROL->field05 = 0;
    D_801AB84C = func_00102FA0();
    if (D_801AB84C == 0) {
        func_000ecf94();
        if (D_801F0DE0 != 0x13) {
            func_00147FF4((Ovl08Camera *)D_8018F58C);
        }
    }
    func_000ecbe0(0x1000);
    func_000ecc4c(0x1000);
    func_000eccb8(0x1000);
    if (D_801936E0 != 0) {
        func_001BA140();
    }
    if (D_801AB84C != 0) {
        u8 *f = &D_800E7A32;
        *f |= 2;
    }
}

void func_000ec598(int slot) {
    s32 *st;
    D_8018F58C = ((CamF63 **)g_scenario_resource_containers)[g_scenario_resource_containers[0x30] - 10];
    func_00008A74(D_800E7A36, D_800E7A38, D_800E7A3A, D_800E7A3C);
    func_00104D74(D_8018F58C);
    if (D_801F0DE0 != 0x13) {
        func_00148E20(MAP_CONTROL->field10 < 37.0f, (Ovl08Camera *)D_8018F58C);
    }
    st = &D_801F0DE0;
    if (*st == 0x1B) {
        scenario_end_draw_particle_bursts();
    }
    func_000ecd24(D_800E7A36, D_800E7A38);
    if (*st == 0x29) {
        func_0017841C();
    }
    if (*st != 0x13) {
        func_00115440();
    }
    if (D_8018F590 != 0) {
        func_001A4020();
        func_001A3768();
    }
}

static inline u16 select_command(void)
{
    if (!D_800E810E) {
        return 0xFFFE;
    } else {
        switch (D_801AB84C) {
        case -1:
            boot_resource_probe_dispatch_prepare(14);
            boot_resource_probe_dispatch_prepare(15);
            return 0xFFFD;
        case 1: return 1;
        case 2: return 6;
        case 3: return 2;
        case 4: return 0x8002;
        case 5: return 0x15;
        case -3:
            if ((u32)(D_8018F481 - 0x41) >= 2) return 0xFFFD;
            return 0xFFFE;
        default:
            return 0xFFFE;
        }
    }
}

void func_000ec6d4(int slot)
{
    func_00019e10();
    if (D_801936E0) {
        func_001BADD0();
    }
    D_800C4C26 = select_command();
    boot_command_stream_resource_node_dispatch(-17);
}

void func_000ec7b8(s32 i, Blk58 *dst) {
    *dst = *(Blk58 *)g_state_slot_records[i].slotsA[g_state_slot_records[i].unk90[0]];
}

static inline void set_text(s32 slot, u16 text, u8 flag4, u8 flag8)
{
    u32 flags;
    s16 high = (text / 256) | 0x80;

    g_state_slot_records[slot].unk89 = text;
    g_state_slot_records[slot].unk88 = high;
    flags = flag4 ? 4 : 0;
    if (flag8) flags |= 8;
    g_state_slot_records[slot].unk8A = flags;
}

static inline void set_geometry(s32 slot, u8 windowId, u16 x, u16 y, u16 targetX, u16 targetY,
                                s16 packed, u8 lowByte)
{
    g_state_slot_records[slot].unk8C = x >> 8;
    g_state_slot_records[slot].unk8D = x;
    g_state_slot_records[slot].unk8F = windowId;
    g_state_slot_records[slot].unk90[1] = 8;
    g_state_slot_records[slot].unk90[2] = (u32)packed >> 8;
    g_state_slot_records[slot].unk90[3] = lowByte;
    g_state_slot_records[slot].unk94 = y >> 8;
    g_state_slot_records[slot].unk95 = y;
    g_state_slot_records[slot].unk8E = targetX >> 8;
    g_state_slot_records[slot].unk90[0] = targetX;
    g_state_slot_records[slot].unk8B = targetY;
}

s32 func_000ec838(u8 windowId, u16 text, u16 x, u16 y,
                  u16 targetX, u16 targetY, s16 packed, u8 flag4, u8 flag8)
{
    u16 lowWord = packed;
    s32 slot = ui_set_scroll_window((s32)func_000E5968, 0, 0, 0, 0);

    bzero(&g_state_slot_records[slot].unk88, 16);
    set_text(slot, text, flag4, flag8);
    set_geometry(slot, windowId, x, y, targetX, targetY, packed, lowWord);
    return slot;
}

s32 func_000ec9ec(u8 window_id) {
    s32 slot;
    for (slot = 0; slot < 6; slot++) {
        if ((g_state_slot_records[slot].flags & 0x8000) &&
            g_state_slot_records[slot].owner == func_000E5968 &&
            g_state_slot_records[slot].unk8F == window_id) {
            return (g_state_slot_records[slot].unk8A & 1) * 2;
        }
    }
    return (-((D_8019EE48 & 2) != 0) & 3) | 1;
}

void func_000eca88(void) {
    u8 *p = MAP_OPTIONS;
    D_8018F568 = 0;
    D_8018F56C = 1;
    D_8018F56D = 1;
    *p |= 6;
}

void func_000ecabc(int index) {
    D_8018F568 = 0;
    D_8018F56C = 1;
    D_8018F56D = 1;
    MAP_OPTIONS[(index + 2) / 4] |= 1 << (((index * 2) + 5) & 7);
    MAP_OPTIONS[(index + 3) / 4] |= 1 << (((index * 2) + 6) & 7);
}

void func_000ecb58(int index) {
    MAP_OPTIONS[(index + 2) / 4] &= ~(1 << (((index * 2) + 5) & 7));
    MAP_OPTIONS[(index + 3) / 4] &= ~(1 << (((index * 2) + 6) & 7));
}

static void func_000ecbe0(u32 step) {
    if (D_8018F53C == 0) {
        D_8018F530 += step;
        if (D_8018F530 > 0x10000) {
            D_8018F530 = 0x10000;
        }
    } else if (D_8018F530 < step) {
        D_8018F530 = 0;
    } else {
        D_8018F530 -= step;
    }
}

static void func_000ecc4c(u32 step) {
    if (D_8018F53D == 0) {
        D_8018F534 += step;
        if (D_8018F534 > 0x10000) {
            D_8018F534 = 0x10000;
        }
    } else if (D_8018F534 < step) {
        D_8018F534 = 0;
    } else {
        D_8018F534 -= step;
    }
}

static void func_000eccb8(u32 step) {
    if (D_8018F53E == 0) {
        D_8018F538 += step;
        if (D_8018F538 > 0x10000) {
            D_8018F538 = 0x10000;
        }
    } else if (D_8018F538 < step) {
        D_8018F538 = 0;
    } else {
        D_8018F538 -= step;
    }
}

static void func_000ecd24(s32 x, s32 y) {
    CombatDrawCommand *g;
    func_0004c7d4(320, 240, D_800E7A36, D_800E7A38, D_800E7A3A, D_800E7A3C);
    /* The second store uses a separate byte view to retain both writes in KMC. */
    D_8018F480 = 0;
    *(s8 *)&D_8018F480 = 0;
    g = g_display_list_cursor++;
    g->first = 0xDE000000;
    g->second = (u32)D_80186BD0;
    g = g_display_list_cursor++;
    g->first = 0xDE000000;
    g->second = (u32)D_80186BD0;
    func_000e48f0();
    func_00104E34();
    func_000ed0a0();
    g = g_display_list_cursor++;
    g->first = 0xDE000000;
    g->second = (u32)D_80186D90;
}

static void func_000ecdf8(void) {
    MtxEB t;
    MtxEB r;
    s32 i;
    func_000225d0(&D_801AD290, -160.0f, 160.0f, -120.0f, 120.0f, -100.0f, 100.0f, 1.0f);
    guScale(&D_801AD2D0, 0.6f, 0.6f, 0.6f);
    guRotate(&D_801AD310, 90.0f, 0.0f, 1.0f, 0.0f);
    for (i = 0; i < 8; i++) {
        guTranslate(&t, D_801AB940[i][0], D_801AB940[i][1], 0.0f);
        guRotate(&r, i * 45.0f, 0.0f, 0.0f, -1.0f);
        func_00028740(&r, &t, &D_801AD350[i]);
    }
}

static void func_000ecf94(void) {
    MapControl *control = MAP_CONTROL;
    for (control->angle += 10; control->angle > 360; control->angle -= 360) {
    }
    if (MAP_CONTROL->flags & 1) {
        if (MAP_CONTROL->displacement > 0) {
            MAP_CONTROL->displacement--;
        }
        if (MAP_CONTROL->alpha < 0xFF) {
            if (MAP_CONTROL->alpha + 25 >= 0x100) {
                MAP_CONTROL->alpha = 0xFF;
            } else {
                MAP_CONTROL->alpha += 25;
            }
        }
    } else {
        if (MAP_CONTROL->displacement < 15) {
            MAP_CONTROL->displacement++;
        }
        if (MAP_CONTROL->alpha != 0) {
            if (MAP_CONTROL->alpha < 26) {
                MAP_CONTROL->alpha = 0;
            } else {
                MAP_CONTROL->alpha -= 25;
            }
        }
    }
    if (MAP_CONTROL->alpha == 0) {
        MAP_CONTROL->angle = 0;
    }
}

#define MATRIX_ADDRESS(matrix) ((u32)((u8 *)(matrix) - 0x80000000U))

static void func_000ed0a0(void)
{
    MtxEB rotation, *translation;
    s32 index;
    u8 mode = 0;
    float offset, angle;
    if (!MAP_CONTROL->alpha) return;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801AB8B8);
    if (MAP_CONTROL->alpha < 255) {
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | MAP_CONTROL->alpha);
        COMBAT_DRAW_PAIR(0xE200001C, 0x004041C8);
    }
    translation = &g_active_frame_buffers->matrices[gCardMatrixCount++];
    angle = MAP_CONTROL->displacement * 0.5f;
    angle = angle * angle * 0.6f;
    guTranslate(translation, 0.0f, -12.0f - angle, 0.0f);
    for (index = 0; index < 8; index++) {
        angle = MAP_CONTROL->angle + index * 22.5f;
        while (angle > 360.0f) angle -= 360.0f;
        mode = func_000ed414(mode, angle);
        guRotate(&rotation, angle, 0.0f, 1.0f, 0.0f);
        func_00028740(&rotation, &D_801AD350[index], &g_active_frame_buffers->matrices[gCardMatrixCount]);
        COMBAT_DRAW_PAIR(0xDA380003, MATRIX_ADDRESS(&g_active_frame_buffers->matrices[gCardMatrixCount++]));
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801AB918);
        angle += 90.0f;
        while (angle > 360.0f) angle -= 360.0f;
        mode = func_000ed414(mode, angle);
        COMBAT_DRAW_PAIR(0xDA380001, MATRIX_ADDRESS(translation));
        COMBAT_DRAW_PAIR(0xDA380001, MATRIX_ADDRESS(&D_801AD310));
        COMBAT_DRAW_PAIR(0xDA380001, MATRIX_ADDRESS(&D_801AD2D0));
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801AB918);
    }
}

#undef MATRIX_ADDRESS

static u8 func_000ed414(u8 mode, f32 y) {
    if ((y >= 350.0f) | (y <= 9.0f) || (y >= 170.0f) & (y <= 189.0f)) {
        if (mode != 1) {
            CombatDrawCommand *g = g_display_list_cursor++;
            g->first = 0xFCFFFFFF;
            g->second = 0xFFFDF6FB;
            mode = 1;
        }
    } else if (mode != 2) {
        CombatDrawCommand *g = g_display_list_cursor++;
        g->first = 0xFCFFFFFF;
        g->second = 0xFFFE773B;
        mode = 2;
    }
    return mode;
}

const f32 D_801ABDD8[8][2][4][3] = {
    {
        {
            { 0.7f, 0.5f, 0.5f },
            { 0.42f, 0.42f, 0.42f },
            { 0.7f, 0.5f, 0.5f },
            { 0.38f, 0.3f, 0.25f },
        },
        {
            { 0.33f, 0.33f, 0.33f },
            { 0.42f, 0.42f, 0.42f },
            { 0.33f, 0.33f, 0.33f },
            { 0.5f, 0.3f, 0.25f },
        },
    },
    {
        {
            { 0.8f, 0.9f, 0.7f },
            { 0.45f, 0.45f, 0.45f },
            { 0.8f, 0.9f, 0.7f },
            { 0.45f, 0.45f, 0.45f },
        },
        {
            { 0.34f, 0.34f, 0.34f },
            { 0.45f, 0.45f, 0.45f },
            { 0.34f, 0.34f, 0.34f },
            { 0.45f, 0.45f, 0.45f },
        },
    },
    {
        {
            { 1.0f, 1.0f, 1.0f },
            { 0.45f, 0.45f, 0.45f },
            { 1.0f, 1.0f, 1.0f },
            { 0.45f, 0.45f, 0.45f },
        },
        {
            { 0.35f, 0.45f, 0.35f },
            { 0.45f, 0.45f, 0.45f },
            { 0.35f, 0.45f, 0.35f },
            { 0.45f, 0.45f, 0.45f },
        },
    },
    {
        {
            { 0.8f, 0.8f, 0.7f },
            { 0.45f, 0.45f, 0.45f },
            { 0.8f, 0.8f, 0.7f },
            { 0.45f, 0.45f, 0.45f },
        },
        {
            { 0.32f, 0.3f, 0.28f },
            { 0.45f, 0.45f, 0.45f },
            { 0.32f, 0.3f, 0.28f },
            { 0.45f, 0.45f, 0.45f },
        },
    },
    {
        {
            { 0.7f, 0.4f, 0.4f },
            { 0.42f, 0.42f, 0.38f },
            { 0.16f, 0.0f, 0.0f },
            { 0.42f, 0.42f, 0.42f },
        },
        {
            { 0.4f, 0.4f, 0.4f },
            { 0.4f, 0.4f, 0.4f },
            { 0.5f, 0.28f, 0.26f },
            { 0.42f, 0.42f, 0.42f },
        },
    },
    {
        {
            { 0.35f, 0.35f, 0.4f },
            { 0.4f, 0.4f, 0.4f },
            { 0.35f, 0.35f, 0.4f },
            { 0.4f, 0.4f, 0.4f },
        },
        {
            { 0.35f, 0.35f, 0.4f },
            { 0.25f, 0.25f, 0.25f },
            { 0.35f, 0.35f, 0.4f },
            { 0.25f, 0.25f, 0.25f },
        },
    },
    {
        {
            { 0.3f, 0.3f, 0.5f },
            { 0.3f, 0.3f, 0.5f },
            { 0.3f, 0.3f, 0.5f },
            { 0.3f, 0.3f, 0.5f },
        },
        {
            { 0.3f, 0.3f, 0.5f },
            { 0.3f, 0.3f, 0.5f },
            { 0.3f, 0.3f, 0.5f },
            { 0.3f, 0.3f, 0.5f },
        },
    },
    {
        {
            { 0.45f, 0.45f, 0.45f },
            { 0.4f, 0.4f, 0.4f },
            { 0.45f, 0.45f, 0.45f },
            { 0.4f, 0.4f, 0.4f },
        },
        {
            { 0.32f, 0.32f, 0.32f },
            { 0.4f, 0.4f, 0.4f },
            { 0.32f, 0.32f, 0.32f },
            { 0.4f, 0.4f, 0.4f },
        },
    },
};

const f32 D_801AC0D8[8] = { 0.0f, 30.0f, 90.0f, 150.0f, 180.0f, 210.0f, 270.0f, 330.0f };
