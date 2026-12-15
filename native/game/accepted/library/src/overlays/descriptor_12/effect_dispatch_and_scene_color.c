/*
 * Dispatch effect codes through D_8021FCC0 and track four result slots.
 * Manage scene color and call f3 on completion to clear the pending
 * source effect in battle.
 */
#include "common/types.h"
#include "game/combat_draw.h"
#include "game/effect_geometry_points.h"
#include "game/effect_setup_lists.h"
#include "game/battle_scene_color.h"
#include "game/effect_presentation_p06_internal.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_presentation_p05.h"
#include "game/effect_handlers_p07.h"

struct EffectContext0CState;
struct P01ExtendedRootState;
struct P01RepeatedRootState;
struct P01RootState;
struct P03LoopState;
struct P04CounterState;
struct P04ListState;
struct P04ObjectPointerState;
struct P04Pointers0CState;
struct P04PointersState;
struct P04RootState;
struct P04ShortState;
struct P04TwoByteState;
struct P04Value0CState;
struct P05ChoreographyRootState;
struct P05LoopState;
struct P05ObjectRootState;
struct P05PointerState;
struct P05TableRootState;
struct P05Value0CState;

s32 func_00276e48(u16 message, struct P04PointersState *state);
s32 func_0024EE08(u16 message, struct P01RootState *state);
s32 func_0024EF74(u16 message, struct P01ExtendedRootState *state);
s32 func_0024F174(u16 message, struct P04RootState *state);
s32 func_0024F334(u16 message, struct P04RootState *state);
s32 func_0024F4F4(u16 message, struct P04ListState *state);
s32 func_0024FA70(u16 message, struct P01RootState *state);
s32 func_0024FC0C(u16 message, struct P01ExtendedRootState *state);
s32 func_0024FE10(u16 message, struct P04RootState *state);
s32 func_0024FFD8(u16 message, struct P04RootState *state);
s32 func_002501A0(u16 message, struct P04ShortState *state);
s32 func_00277BAC(u16 message, struct P04PointersState *state);
s32 func_002502DC(u16 message, struct P03LoopState *state);
s32 func_002504C4(u16 message, struct P03LoopState *state);
s32 func_002506EC(u16 message, struct P01RootState *state);
s32 func_00250898(u16 message, struct P01ExtendedRootState *state);
s32 func_00250A5C(u16 message, struct P04RootState *state);
s32 func_00250C24(u16 message, struct P04RootState *state);
s32 func_00250F9C(u16 message, struct P04ShortState *state);
s32 func_002510E0(u16 message, struct P05LoopState *state);
s32 func_002515B4(u16 message, struct P05LoopState *state);
s32 func_00251A64(u16 message, struct P05PointerState *state);
s32 func_00251D5C(u16 message, struct P05PointerState *state);
s32 func_00252548(u16 message, struct P01RootState *state);
s32 func_002526CC(u16 message, struct P01ExtendedRootState *state);
s32 func_002528B8(u16 message, struct P03LoopState *state);
s32 func_00252D64(u16 message, struct P01RootState *state);
s32 func_00252ED0(u16 message, struct P01ExtendedRootState *state);
s32 func_002530C4(u16 message, struct P03LoopState *state);
s32 func_00253610(u16 message, struct P01RootState *state);
s32 func_00253738(u16 message, struct P01ExtendedRootState *state);
s32 func_00253AB4(u16 message, struct P01ExtendedRootState *state);
s32 func_00253D18(u16 message, struct P01RepeatedRootState *state);
s32 func_0025402C(u16 message, struct P03LoopState *state);
s32 func_00254718(u16 message, struct P01RootState *state);
s32 func_002548AC(u16 message, struct P01ExtendedRootState *state);
s32 func_00254A58(u16 message, struct P04RootState *state);
s32 func_00254BD4(u16 message, struct P04RootState *state);
s32 func_00254D50(u16 message, struct P03LoopState *state);
s32 func_00254F34(u16 message, struct P04ShortState *state);
s32 func_002550A4(u16 message, struct P04CounterState *state);
s32 func_00255344(u16 message, struct P04RootState *state);
s32 func_00255540(u16 message, struct P04CounterState *state);
s32 func_002557C4(u16 message, struct P03LoopState *state);
s32 func_002559E0(u16 message, struct P04ShortState *state);
s32 func_00255B20(u16 message, struct P04RootState *state);
s32 func_00255C8C(u16 message, struct P05PointerState *state);
s32 func_00255F00(u16 message, struct P05PointerState *state);
s32 func_00256128(u16 message, struct P03LoopState *state);
s32 func_0025DD90(u16 message, struct P04TwoByteState *state);
s32 func_0025DF2C(u16 message, u8 *state);
s32 func_0025DE78(u16 message, u8 *state);
s32 func_0025753C(u16 message, struct EffectContext0CState *state);
s32 func_00257718(u16 message, struct P04Value0CState *state);
s32 func_0025786C(u16 message, struct P04Pointers0CState *state);
s32 func_00257B44(u16 message, struct EffectContext0CState *state);
s32 func_00257C6C(u16 message, struct EffectContext0CState *state);
s32 func_00257DEC(u16 message, struct EffectContext0CState *state);
s32 func_002587EC(u16 message, struct P05ChoreographyRootState *state);
s32 func_00258E68(u16 message, struct EffectContext0CState *state);
s32 func_00259230(u16 message, struct P05TableRootState *state);
s32 func_00259A8C(u16 message, struct P04Value0CState *state);
s32 func_00259C44(u16 message, struct EffectContext0CState *state);
s32 func_00259EC8(u16 message, struct EffectContext0CState *state);
s32 func_0025A0B0(u16 message, struct P04Value0CState *state);
s32 func_0025A1BC(u16 message, struct P04Value0CState *state);
s32 func_0025A2F0(u16 message, struct P04Value0CState *state);
s32 func_0025A450(u16 message, struct P04ObjectPointerState *state);
s32 func_0025A5A4(u16 message, struct P04Value0CState *state);
s32 func_0025A6B0(u16 message, struct P04Value0CState *state);
s32 func_0025A804(u16 message, struct P05ObjectRootState *state);
s32 func_0025AACC(u16 message, struct P05Value0CState *state);
s32 func_0025AD30(u16 message, struct P04Value0CState *state);
s32 func_0025AE64(u16 message, struct P05TableRootState *state);
s32 func_0025B0A4(u16 message, struct P04Value0CState *state);
s32 func_0025B264(u16 message, struct P05Value0CState *state);
s32 func_0025B394(u16 message, struct P04Value0CState *state);
s32 func_00278FC0(u16 message, u8 *payload);
s32 func_00279154(u16 message, u8 *payload);
int func_0025DFE0(u32 message, void *payload);

static const u16 s_8021F68C[] = {
    13, 12, 11, 14, 0, 0, 13, 12, 11, 14, 15, 16,
    0, 0, 17, 18, 19, 20, 21, 0, 24, 25, 26, 27,
    28, 0, 31, 32, 33, 0, 40, 35, 36, 37, 0, 0,
    41, 42, 43, 44, 0, 0, 41, 42, 43, 44, 45, 46,
    0, 0, 47, 48, 49, 0, 47, 50, 51, 0, 52, 0,
    55, 53,
};
const u16 D_8021F708[] = {
    54, 0, 56, 57, 0, 0, 57, 58, 59, 0, 60, 61,
    62, 0, 60, 63, 64, 0, 65, 0, 69, 66, 67, 68,
    0, 0, 70, 71, 72, 73, 0, 0, 70, 71, 74, 73,
    0, 0, 75, 76, 0, 0, 78, 79, 0, 0, 81, 0,
    84, 82, 83, 0, 85, 0, 86, 87, 88, 0, 90, 91,
    92, 0, 94, 95, 96, 0, 94, 95, 97, 0, 98, 99,
    100, 101, 102, 103, 0, 0, 98, 99, 100, 101, 104, 105,
    0, 0, 106, 107, 0, 0, 108, 109, 110, 111, 112, 0,
    113, 117, 118, 121, 114, 115, 116, 0, 122, 123, 124, 126,
    128, 129, 0, 0, 130, 131, 133, 0, 136, 0, 140, 141,
    142, 0, 140, 141, 142, 143, 0, 0, 144, 145, 146, 148,
    149, 0, 150, 151, 152, 154, 155, 0, 156, 157, 158, 0,
    159, 160, 161, 0, 159, 160, 164, 162, 163, 0, 166, 167,
    169, 0, 166, 167, 171, 0, 173, 0, 174, 175, 176, 177,
    178, 0, 174, 175, 176, 177, 178, 183, 179, 180, 182, 182,
    0, 0, 184, 185, 186, 187, 188, 0, 184, 185, 186, 189,
};
const u16 D_8021F888[] = {
    188, 0, 190, 191, 0, 0, 192, 193, 194, 195, 0, 0,
    192, 193, 198, 195, 0, 0, 200, 201, 202, 0, 203, 204,
    205, 0, 206, 0, 207, 208, 0, 0, 209, 210, 211, 0,
    212, 213, 214, 215, 0, 0, 217, 218, 219, 220, 0, 0,
    223, 224, 226, 0, 227, 228, 0, 0, 227, 229, 0, 0,
    230, 231, 232, 234, 235, 0, 236, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 249, 250, 251, 252, 253, 0, 254, 255,
    256, 257, 258, 259, 0, 0, 260, 261, 262, 263, 0, 0,
    264, 266, 267, 269, 270, 0, 271, 272, 273, 0, 274, 275,
    276, 0, 277, 278, 279, 280, 0, 0, 281, 282, 283, 284,
    0, 0, 285, 286, 287, 288, 0, 0, 289, 290, 291, 292,
    293, 0, 294, 295, 296, 297, 298, 299, 0, 0, 300, 301,
    302, 303, 304, 305, 0, 0, 306, 307, 308, 309, 310, 0,
    311, 312, 313, 314, 315, 316, 317, 0, 318, 319, 0, 0,
    320, 321, 322, 323, 324, 0, 325, 326, 327, 328, 329, 0,
    330, 331, 332, 333, 334, 0, 335, 336, 0, 0, 337, 338,
    339, 340, 0, 0, 341, 342, 343, 344, 345, 0, 346, 347,
    348, 349, 0, 0, 350, 351, 352, 354, 354, 355, 356, 358,
    0, 0, 359, 360, 361, 0, 363, 364, 365, 366, 0, 0,
    368, 369, 370, 371, 372, 0, 373, 0, 375, 376, 377, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 237, 238, 239, 240, 0, 0, 241, 242,
    0, 0, 0, 0,
};
static const u16 *const s_8021FAA0[] = {
    &s_8021F68C[0], &s_8021F68C[6], &s_8021F68C[14], &s_8021F68C[20],
    &s_8021F68C[26], &s_8021F68C[30], &s_8021F68C[30], &s_8021F68C[30],
    &s_8021F68C[36], &s_8021F68C[42], &s_8021F68C[50], &s_8021F68C[54],
    &s_8021F68C[58], &s_8021F68C[60], &s_8021F68C[60], &s_8021F68C[60],
    &D_8021F708[2], &D_8021F708[6], &D_8021F708[10], &D_8021F708[14],
    &D_8021F708[18], &D_8021F708[20], &D_8021F708[20], &D_8021F708[20],
    &D_8021F708[26], &D_8021F708[32], &D_8021F708[38], &D_8021F708[42],
    &D_8021F708[46], &D_8021F708[48], &D_8021F708[48], &D_8021F708[48],
    &D_8021F708[52], &D_8021F708[52], &D_8021F708[54], &D_8021F708[54],
    &D_8021F708[58], &D_8021F708[58], &D_8021F708[58], &D_8021F708[62],
    &D_8021F708[66], &D_8021F708[70], &D_8021F708[78], &D_8021F708[86],
    &D_8021F708[90], &D_8021F708[90], &D_8021F708[90], &D_8021F708[96],
    &D_8021F708[104], &D_8021F708[112], &D_8021F708[116], &D_8021F708[118],
    &D_8021F708[122], &D_8021F708[128], &D_8021F708[134], &D_8021F708[140],
    &D_8021F708[140], &D_8021F708[140], &D_8021F708[144], &D_8021F708[148],
    &D_8021F708[154], &D_8021F708[158], &D_8021F708[162], &D_8021F708[162],
    &D_8021F708[162], &D_8021F708[164], &D_8021F708[170], &D_8021F708[182],
    &D_8021F708[188], &D_8021F888[2], &D_8021F888[2], &D_8021F888[2],
    &D_8021F888[6], &D_8021F888[12], &D_8021F888[18], &D_8021F888[22],
    &D_8021F888[26], &D_8021F888[26], &D_8021F888[26], &D_8021F888[28],
    &D_8021F888[32], &D_8021F888[36], &D_8021F888[42], &D_8021F888[48],
    &D_8021F888[48], &D_8021F888[48], &D_8021F888[52], &D_8021F888[56],
    &D_8021F888[60], &D_8021F888[60], &D_8021F888[66], &D_8021F888[66],
    &D_8021F888[66], &D_8021F888[68], &D_8021F888[70], &D_8021F888[72],
    &D_8021F888[74], &D_8021F888[76], &D_8021F888[82], &D_8021F888[90],
    &D_8021F888[96], &D_8021F888[102], &D_8021F888[106], &D_8021F888[110],
    &D_8021F888[116], &D_8021F888[122], &D_8021F888[128], &D_8021F888[134],
    &D_8021F888[142], &D_8021F888[150], &D_8021F888[156], &D_8021F888[164],
    &D_8021F888[168], &D_8021F888[174], &D_8021F888[180], &D_8021F888[186],
    &D_8021F888[190], &D_8021F888[196], &D_8021F888[202], &D_8021F888[208],
    &D_8021F888[218], &D_8021F888[222], &D_8021F888[228], &D_8021F888[234],
    &D_8021F888[236], &D_8021F888[240], &D_8021F888[242], &D_8021F888[244],
    &D_8021F888[246], &D_8021F888[248], &D_8021F888[250], &D_8021F888[252],
    &D_8021F888[254], &D_8021F888[256], &D_8021F888[262], &D_8021F888[266],
};

/* The dispatch routine passes the selected entry on as an opaque address. */
typedef void (*EffectEntry)(void);
static const EffectEntry D_8021FCC0[] = {
    (EffectEntry)func_002762F0, (EffectEntry)func_0027651C, (EffectEntry)func_00276998,
    (EffectEntry)func_00276ce8, (EffectEntry)func_00276e48, (EffectEntry)func_0026d354,
    (EffectEntry)func_0026d354, (EffectEntry)func_0026d354, (EffectEntry)func_0024EE08,
    (EffectEntry)func_0024EF74, (EffectEntry)func_0024F174, (EffectEntry)func_0024F334,
    (EffectEntry)func_0024F4F4, (EffectEntry)func_0026e20c, (EffectEntry)func_0026e20c,
    (EffectEntry)func_0026e20c, (EffectEntry)func_0024FA70, (EffectEntry)func_0024FC0C,
    (EffectEntry)func_0024FE10, (EffectEntry)func_0024FFD8, (EffectEntry)func_002501A0,
    (EffectEntry)func_0026ee18, (EffectEntry)func_0026ee18, (EffectEntry)func_0026ee18,
    (EffectEntry)func_00277568, (EffectEntry)func_00277714, (EffectEntry)func_002778D4,
    (EffectEntry)func_00277A40, (EffectEntry)func_00277BAC, (EffectEntry)func_00270BF4,
    (EffectEntry)func_00270BF4, (EffectEntry)func_00270BF4, (EffectEntry)func_002502DC,
    (EffectEntry)func_002502DC, (EffectEntry)func_002504C4, (EffectEntry)func_002504C4,
    (EffectEntry)func_00271A10, (EffectEntry)func_00271A10, (EffectEntry)func_00271A10,
    (EffectEntry)func_002506EC, (EffectEntry)func_00250898, (EffectEntry)func_00250A5C,
    (EffectEntry)func_00250C24, (EffectEntry)func_00250F9C, (EffectEntry)func_00272374,
    (EffectEntry)func_00272374, (EffectEntry)func_00272374, (EffectEntry)func_002510E0,
    (EffectEntry)func_002515B4, (EffectEntry)func_00251A64, (EffectEntry)func_00251D5C,
    (EffectEntry)func_00252548, (EffectEntry)func_002526CC, (EffectEntry)func_00277F90,
    (EffectEntry)func_00278278, (EffectEntry)func_002528B8, (EffectEntry)func_002528B8,
    (EffectEntry)func_002528B8, (EffectEntry)func_00252D64, (EffectEntry)func_00252ED0,
    (EffectEntry)func_00278B00, (EffectEntry)func_00278D5C, (EffectEntry)func_002530C4,
    (EffectEntry)func_002530C4, (EffectEntry)func_002530C4, (EffectEntry)func_00253610,
    (EffectEntry)func_00253738, (EffectEntry)func_00253AB4, (EffectEntry)func_00253D18,
    (EffectEntry)func_0025402C, (EffectEntry)func_0025402C, (EffectEntry)func_0025402C,
    (EffectEntry)func_00254718, (EffectEntry)func_002548AC, (EffectEntry)func_00254A58,
    (EffectEntry)func_00254BD4, (EffectEntry)func_00254D50, (EffectEntry)func_00254D50,
    (EffectEntry)func_00254D50, (EffectEntry)func_00254F34, (EffectEntry)func_002550A4,
    (EffectEntry)func_00255344, (EffectEntry)func_00255540, (EffectEntry)func_002557C4,
    (EffectEntry)func_002557C4, (EffectEntry)func_002557C4, (EffectEntry)func_002559E0,
    (EffectEntry)func_00255B20, (EffectEntry)func_00255C8C, (EffectEntry)func_00255F00,
    (EffectEntry)func_00256128, (EffectEntry)func_00256128, (EffectEntry)func_00256128,
    (EffectEntry)func_0025DD90, (EffectEntry)func_00279810, (EffectEntry)func_0025DF2C,
    (EffectEntry)func_0025DE78, (EffectEntry)func_00256940, (EffectEntry)func_00256F58,
    (EffectEntry)func_0025753C, (EffectEntry)func_00257718, (EffectEntry)func_0025786C,
    (EffectEntry)func_00257B44, (EffectEntry)func_00257C6C, (EffectEntry)func_00257DEC,
    (EffectEntry)func_002587EC, (EffectEntry)func_00258E68, (EffectEntry)func_00259230,
    (EffectEntry)func_00259904, (EffectEntry)func_00259A8C, (EffectEntry)func_00259C44,
    (EffectEntry)func_00259EC8, (EffectEntry)func_0025A0B0, (EffectEntry)func_0025A1BC,
    (EffectEntry)func_0025A2F0, (EffectEntry)func_0025A450, (EffectEntry)func_0025A5A4,
    (EffectEntry)func_0025A6B0, (EffectEntry)func_0025A804, (EffectEntry)func_0025AACC,
    (EffectEntry)func_0025AD30, (EffectEntry)func_0025AE64, (EffectEntry)func_0025B0A4,
    (EffectEntry)func_0025B264, (EffectEntry)func_0025B394, (EffectEntry)func_0027370C,
    (EffectEntry)func_00273800, (EffectEntry)func_002738F0, (EffectEntry)func_002739E0,
    (EffectEntry)func_00273AD8, (EffectEntry)func_00273BD0, (EffectEntry)func_00273CC0,
    (EffectEntry)func_00273DB0, (EffectEntry)func_00278FC0, (EffectEntry)func_00279154,
    (EffectEntry)func_0025DFE0,
};

typedef struct RecordValue {
    u8 unknown00[4];
    s32 value04;
} RecordValue;

typedef struct ResultRecord {
    u16 state;
    u16 flags;
    RecordValue *value04;
    s32 value08;
    s16 code;
    u8 byte0E;
    u8 components[3];
    u8 byte12;
    u8 pad13;
} ResultRecord;

extern u8 D_80220DB8[];

s32 D_80220DB0;
ResultRecord *D_80220E08;

/* One RGB triple per dispatch slot. Some triples straddle word boundaries. */
u8 D_8021FEE0[] = {
     70,  70, 220,  70,  70, 220,  70,  70, 220,  70,  70, 220,
     40,  80, 230, 128, 128,  30, 128, 128,  30, 128, 128,  30,
    140,  80,  72, 140,  80,  72, 140,  80,  72, 140,  80,  72,
    140,  80,  72, 160,  96,  96, 160,  96,  96, 160,  96,  96,
     50, 100,  40,  50, 100,  40,  50, 100,  40,  50, 100,  40,
     52,  98,  37,  50, 100,  40,  50, 100,  40,  50, 100,  40,
     50, 125, 255,  50, 125, 255,  50, 125, 255,  50, 125, 255,
      0,  90, 140,  50, 125, 255,  50, 125, 255,  50, 125, 255,
     64,  80, 200,  64,  80, 200,  64,  80, 200,  64,  80, 200,
     64,  80, 200,  64,  80, 200,  64,  80, 200,  85,   0, 255,
     85,   0, 255,  65,   0, 210,  65,   0, 210,  85,   0, 200,
     70,   0, 200,  70,   0, 200,  70,   0, 200,  40,  80, 175,
    130,  70,  10, 110,  70,  10,  50, 120, 255,  96,  64, 200,
     96,  64, 200,  85,  85, 190,  85,  85, 190,  34,  78,  93,
     34,  78,  93,  34,  78,  93, 120,  50, 200, 120,  50, 200,
    120,  50, 200, 120,  50, 200, 110,  70, 220, 110,  70, 220,
    110,  70, 220, 130,  70,  16, 130,  70,  16, 130,  70,  16,
    130,  70,  16,  97,  81,  38,  97,  81,  38,  97,  81,  38,
    111, 111, 140, 111, 111, 140, 100, 160, 255, 100, 160, 255,
     50, 140, 180,  50, 140, 180,  50, 140, 180, 110,  75, 140,
    110,  75, 140,  40,  13, 128,  40,  13, 128,  45,  13, 140,
     45,  13, 140,  45,  13, 140,  70,  65, 140,  70,  65, 140,
     95,  45, 165,  95,  45, 165,  89,  48,  76,  89,  48,  76,
     89,  48,  76, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255,  40,  40, 110, 105, 105, 115, 140, 190, 180,
    100, 100, 150, 200, 190, 240, 190, 140, 170, 165, 128, 128,
     80,  80, 150, 130,  80, 255, 100, 100,  30, 130, 100,  30,
    200, 200, 200, 200, 200, 200,  55,  55, 200,  70,  70, 170,
     65,  65, 255, 180,  85,   0, 100,  85,   0,   0, 130, 200,
     60,  60, 200, 160, 200,  25, 120, 128,  30, 190, 190, 170,
    170,  80,   0, 200, 120,  25,  50, 160, 255,  30,  80, 160,
    115,   0, 170, 120, 128,  30,  65,  65, 255, 180,  85,   0,
    100,  85,   0,   0, 135, 200,  60,  60, 200,  95,  45, 165,
     40,  40, 110, 100, 100, 220, 100, 100, 220, 255, 255, 255,
};
s16 D_80220078[][3] = {
    { 100, 100, 100 }, { 80, 80, 80 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
    { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 }, { 100, 100, 100 },
};

static u32 s_colorPadding[2] = { 0 };
static u8 s_color_80220200[16] = { 230, 230, 230 };

u32 D_80220210[] = {
    0x00000000, 0x00000000, 0x00000000, 0x01A93940,
    0x01BA6410, 0x01C2F008, 0x01B80FF6, 0x01C2FD50,
    0x01D5A47C, 0x00000000, 0x00000000, 0x00000000,
};
typedef struct E03CommandPair {
    u16 mask_00;
    u16 command_02;
} E03CommandPair;
E03CommandPair D_80220240[3] = { { 1, 3 }, { 2, 4 }, { 4, 5 } };
static u32 s_drawModePadding = 0;

/* Model, strip and fan setup commands. */
CombatDrawCommand D_80220250[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE200001C, 0x00404240 },
    { 0xFCFF97FF, 0xFF2CFE7F },
    { 0xE3000C00, 0x00080000 },
    { 0xE3000F00, 0x00010000 },
    { 0xE3001201, 0x00003000 },
    { 0xE3001402, 0x00000C00 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001001, 0x00000000 },
    { 0xE2001E01, 0x00000001 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_802202D0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE200001C, 0x00404240 },
    { 0xFCFFC7FF, 0xFF8E7F3F },
    { 0xD7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
u8 D_80220320[] = { 0, 1, 2, 2 };
s32 D_80220324[] = { 0, 1, 2, 3, 0, 2, 1, 3, 1, 2, 0 };
CombatDrawCommand D_80220350[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_802203A0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE200001C, 0x00552220 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xE2001D00, 0x00000004 },
    { 0xDF000000, 0x00000000 },
};
u16 D_802203F8[] = { 64, 64, 32, 16 };
u16 D_80220400[] = { 64, 64, 32, 16 };
static u32 s_stripPadding[2] = { 0 };
CombatDrawCommand D_80220410[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xE200001C, 0x004041C8 },
    { 0xD9FFFFFF, 0x00000004 },
    { 0xFCFFFFFF, 0xFFFDF6FB },
    { 0xD7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
E05Point6S16 D_80220460 = { 0, 0, 255, 0 };
static u16 s_pointPadding0 = 0;
E05Point6S16 D_80220468 = { 0, 0, 255, 0 };
static u16 s_pointPadding1 = 0;
CombatDrawCommand D_80220470[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xE200001C, 0x004041C8 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xFCFFFFFF, 0xFFFDF8FC },
    { 0xD7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_802204C0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00000001 },
    { 0xE200001C, 0x004049F0 },
    { 0xE2001E01, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFFFFFF },
    { 0xE2001D00, 0x00000000 },
    { 0xD7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_80220520[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE200001C, 0x00507048 },
    { 0xFCFFC7FF, 0xFF8E7F3F },
    { 0xD7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand s_modelSetup[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9D0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00200405 },
    { 0xE2001D00, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_802205B0[] = {
    { 0xDE000000, (u32)s_modelSetup },
    { 0xE200001C, 0x00442078 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_802205D0[] = {
    { 0xDE000000, (u32)s_modelSetup },
    { 0xE200001C, 0x004049D8 },
    { 0xFCFFC7FF, 0xFF8E7F3F },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_802205F0[] = {
    { 0xDE000000, (u32)s_modelSetup },
    { 0xE200001C, 0x004049D8 },
    { 0xFC41C683, 0xFF8FFFFF },
    { 0xDF000000, 0x00000000 },
};

float D_80220610 = -1.0f;
float D_80220614 = 0.0f;
float D_80220618 = 0.0f;
static u32 s_vertexPadding = 0;

typedef struct P02Vec3 { float x, y, z; } P02Vec3;
typedef struct P02Pair270488 { s16 value_00, value_02; } P02Pair270488;

static CombatDrawVertex s_ringVertices[] = {
    { -128,    0, -128, 0, 0, 0, { 0, 0, 0, 255 } },
    { -128,    0,  128, 0, 0, 0, { 0, 0, 0, 255 } },
    {  128,    0,  128, 0, 0, 0, { 0, 0, 0, 255 } },
    {  128,    0, -128, 0, 0, 0, { 0, 0, 0, 255 } },
    {  -40,    0,  -40, 0, 0, 0, { 0, 0, 0, 255 } },
    {  -40,    0,   40, 0, 0, 0, { 0, 0, 0, 255 } },
    {   40,    0,   40, 0, 0, 0, { 0, 0, 0, 255 } },
    {   40,    0,  -40, 0, 0, 0, { 0, 0, 0, 255 } },
};
CombatDrawCommand p02_data_802206A0[] = {
    { 0x01008010, (u32)s_ringVertices },
    { 0x0600020A, 0x00000A08 },
    { 0x0602040C, 0x00020C0A },
    { 0x0604060E, 0x00040E0C },
    { 0x06060008, 0x0006080E },
    { 0xDF000000, 0x00000000 },
};
P02Vec3 p02_data_802206D0 = { 0.0f, 0.0f, -1.0f };
P02Vec3 p02_data_802206DC = { 0.0f, 1.0f, 0.0f };
P02Vec3 p02_data_802206E8 = { 0.0f, 0.0f, 1.0f };
P02Vec3 p02_data_802206F4 = { 0.0f, 1.0f, 0.0f };
P02Vec3 p02_data_80220700 = { 0.0f, 10.0f, 0.0f };
static u32 s_columnPadding = 0;

static CombatDrawVertex s_columnVertices[] = {
    {   32,    0,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {   29,   14,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {   14,   29,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {    0,   32,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {   32,    0, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {   29,   14, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {   14,   29, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {    0,   32, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {    0,   32,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -14,   29,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -29,   14,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -32,    0,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {    0,   32, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -14,   29, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -29,   14, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -32,    0, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -32,    0,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -29,  -14,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -14,  -29,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {    0,  -32,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -32,    0, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -29,  -14, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {  -14,  -29, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {    0,  -32, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {    0,  -32,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {   14,  -29,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {   29,  -14,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {   32,    0,    0, 0, 0, 0, { 0, 0, 0, 0 } },
    {    0,  -32, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {   14,  -29, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {   29,  -14, -100, 0, 0, 0, { 0, 0, 0, 0 } },
    {   32,    0, -100, 0, 0, 0, { 0, 0, 0, 0 } },
};
CombatDrawCommand p02_data_80220910[] = {
    { 0x01020040, (u32)s_columnVertices },
    { 0x06020008, 0x0002080A },
    { 0x0604020A, 0x00040A0C },
    { 0x0606040C, 0x00060C0E },
    { 0x06121018, 0x0012181A },
    { 0x0614121A, 0x00141A1C },
    { 0x0616141C, 0x00161C1E },
    { 0x06222028, 0x0022282A },
    { 0x0624222A, 0x00242A2C },
    { 0x0626242C, 0x00262C2E },
    { 0x06323038, 0x0032383A },
    { 0x0634323A, 0x00343A3C },
    { 0x0636343C, 0x00363C3E },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand p02_data_80220980[] = {
    { 0xFD180000, 0x0F000000 },
    { 0xF5180000, 0x07010040 },
    { 0xE6000000, 0x00000000 },
    { 0xF3000000, 0x070FF100 },
    { 0xE7000000, 0x00000000 },
    { 0xF5180800, 0x00010040 },
    { 0xF2000000, 0x0003C03C },
    { 0xD7000002, 0x7FFF7FFF },
    { 0xDF000000, 0x00000000 },
};
P02Vec3 p02_data_802209C8 = { 0.0f, 1.0f, 0.0f };
float p02_data_802209D4[3] = { 1.2f, 1.2f, 1.2f };

/* X and Z offsets followed by the index sequences used by func_00270488. */
P02Pair270488 p02_pair_802209E0[] = {
    { 0, 76 }, { 0, 38 }, { 0, -38 }, { 0, -76 },
    { 152, 57 }, { 152, 19 }, { 152, -19 }, { 152, -57 },
    { -152, 57 }, { -152, 19 }, { -152, -19 }, { -152, -57 },
};
s16 p02_data_80220A10[12][3] = {
    { 4, 1, -1 }, { 5, 0, -1 }, { 5, 2, -1 },
    { 6, 1, -1 }, { 6, 3, -1 }, { 7, 2, -1 },
    { 8, 1, -1 }, { 9, 0, -1 }, { 9, 2, -1 },
    { 10, 1, -1 }, { 10, 3, -1 }, { 11, 2, -1 },
};
s32 p02_word_80220A58[] = { 22, 25, 28, 40, 43, 46 };
s32 p02_word_80220A70[] = { 20, 23, 26, 38, 41, 44 };
static u32 s_vectorPadding[2] = { 0 };
P06Vec3 p02_data_80220A90 = { 0.0f, 1.0f, 0.0f };
static u32 s_80220A9C = 0;
s32 p07_data_80220AA0[] = { 384, 385, 386 };
s32 p07_data_80220AAC[] = { 9, 10 };
s32 p07_data_80220AB4[] = { 381, 382, 383 };
P07Row7351C p07_data_80220AC0[] = {
    { 0, 5, 0.0f, 23.0f, -4.0f },
    { 0, 3, 0.0f, 13.0f, -9.5f },
    { 0, 1, 0.0f, 17.5f, 9.0f },
};
s32 p07_data_80220AF0[] = { 256, 258 };
s32 p07_data_80220AF8[] = { 390, 391 };
s32 p07_data_80220B00[] = { 392, 393 };
s32 p07_data_80220B08[] = { 398, 399 };
s32 p07_data_80220B10[] = { 400, 401, 402 };
s32 p07_data_80220B1C[] = { 406, 407 };
s32 p07_data_80220B24[] = { 405, 404, 403 };
s32 p07_data_80220B30[] = { 408, 409 };
s32 p07_data_80220B38[] = { 413, 414 };

extern s32 D_801CEAB0;
extern u8 D_800E9C12;
extern s32 D_80221030;
extern s32 D_8020A2D0;
extern s32 D_801D0838;
extern s32 D_801D0734;
extern s32 D_801D070C;
extern float D_801D0768;
extern float D_801D0718;
extern float D_801D0814;
extern s16 D_801D0820;
extern s16 D_801D071C;

/* The extended form inserts a third pointer before the halfword code. */
typedef union {
    s16 code;
    struct {
        u8 *third;
        s16 code;
    } extended;
} ResultArgument;

extern u8 *p06_pointer_80220F68;
extern u8 *p06_pointer_80220F6C;
extern ResultArgument D_80220F70;

extern void bzero(void *memory, s32 bytes);
extern void func_00260210(u16 *source);
extern void battle_call_callback_f3(s32 value);
extern void *func_00262910(void *value, void *argument);

void func_00263190(void)
{
    D_80220DB0 = 0;
    D_80220E08 = 0;
    bzero(D_80220DB8, 0x50);
    D_80221030 = 0;
}

void func_002631CC(void)
{
    u16 values[5];
    u16 restore[5];
    ResultRecord *record = (ResultRecord *)D_80220DB8;
    s32 slot = 0;
    s32 i;

    for (; slot < 4; slot++, record++) {
        if (record->state != 0) {
            switch (record->state) {
            case 1:
                if (record == D_80220E08) {
                    values[0] = 10;
                    for (i = 0; i < 3; i++) {
                        values[i + 1] = record->components[i] * D_80220078[D_801CEAB0][i] / 100;
                        if ((s16)values[i + 1] < 0) {
                            values[i + 1] = 0;
                        } else if ((s16)values[i + 1] >= 255) {
                            values[i + 1] = 255;
                        }
                    }
                    /* Retail does not write values[4] before this call. */
                    func_00260210(values);
                }
                /* Fall through to advance the state. */
            case 3:
            case 4:
                record->state++;
                break;
            case 2:
                if (record->value04->value04 != record->value08) {
                    record->state++;
                }
                break;
            case 5:
                if (record == D_80220E08) {
                    restore[0] = 10;
                    restore[1] = (u8)func_001FFBFC();
                    restore[2] = (u8)func_001FFCC8();
                    restore[3] = (u8)func_001FFDA4();
                    restore[4] = 255;
                    func_00260210(restore);
                }
                battle_call_callback_f3(record->byte0E);
                {
                    /* Local pointers keep KMC from hoisting the switch table base. */
                    const s32 *source_x = &D_801D0838;
                    const s32 *source_y = &D_801D0734;
                    const s32 *source_z = &D_801D070C;
                    float *x = &D_801D0768;
                    float *y = &D_801D0718;
                    float *z = &D_801D0814;
                    s16 *first = &D_801D071C;
                    s16 *second = &D_801D0820;

                    *x = (float)*source_x;
                    *y = (float)*source_y;
                    record->state = 0;
                    *second = 0;
                    *z = (float)*source_z;
                    *first = 255;
                }
                break;
            }
        }
    }
}

void func_00263400(s16 code, u8 *first, u8 *second, u8 *third)
{
    s32 slot = D_80220DB0;
    s16 previousCode = 0;
    ResultRecord *record = (ResultRecord *)D_80220DB8 + slot;
    u8 *flag;
    const EffectEntry *entry;
    const EffectEntry *table;
    s32 lookupCode;
    RecordValue *result;
    s32 entryValue;
    s32 metadataOffset;
    s32 i;
    ResultRecord *walk;

    D_80220DB0 = slot + 1;
    if (D_80220DB0 >= 4) {
        D_80220DB0 = 0;
    }
    if (record->state != 0) {
        for (;;) {
        }
    }
    bzero(record, sizeof(*record));
    flag = &D_800E9C12;
    if (*flag != 1) {
        previousCode = code;
        code = 0x87;
    }
    record->code = code;
    /* KMC needs the volatile byte view to retain the retail reload.
     * The original flag declaration remains unknown. */
    if (*(volatile u8 *)flag != 1) {
        p06_pointer_80220F68 = first;
        p06_pointer_80220F6C = second;
        D_80220F70.code = previousCode;
    } else if ((u16)(code - 0x61) < 0x24) {
        p06_pointer_80220F68 = first;
        p06_pointer_80220F6C = second;
        D_80220F70.extended.third = third;
        D_80220F70.extended.code = code;
    } else {
        p06_pointer_80220F68 = first;
        p06_pointer_80220F6C = second;
        D_80220F70.code = code;
        D_8020A2D0 = code;
    }
    lookupCode = code;
    table = D_8021FCC0;
    entry = &table[lookupCode];
    result = func_00262910((void *)*entry, 0);
    entryValue = (s32)*entry;
    record->value04 = result;
    record->value08 = entryValue;
    record->byte0E = first[0];
    metadataOffset = lookupCode * 3;
    record->components[0] = D_8021FEE0[metadataOffset];
    record->components[1] = D_8021FEE0[metadataOffset + 1];
    record->components[2] = D_8021FEE0[metadataOffset + 2];
    record->byte12 = 0xFF;
    if ((u16)code < 0x5D || (u16)(code - 0x61) < 0x24 || (u16)(code - 0x85) < 2) {
        record->flags |= 1;
    }
    record->state = 1;
    D_80220E08 = 0;
    i = D_80220DB0 - 1;
    if (i != D_80220DB0) {
        s32 stop = D_80220DB0;
        ResultRecord *base = (ResultRecord *)D_80220DB8;
        walk = base + i;
        do {
            if (walk->state != 0 && (walk->flags & 1)) {
                D_80220E08 = walk;
                return;
            }
            i--;
            walk--;
            if (i < 0) {
                walk = base + 3;
                i = 3;
            }
        } while (i != stop);
    }
}
