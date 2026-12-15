/*
 * Stage flame, earth, healing and bane spells, including Fireball and
 * Nightmare. Time moving objects and target contacts, and supply shared
 * placement tables such as D_80209970.
 */
#include "common/types.h"
#include "game/sound_channel.h"
#include "game/effect_presentation_p05.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_commands_e09.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p06_internal.h"

typedef struct P01Vec3 {
    float x, y, z;
} P01Vec3;

typedef struct P01ChildObject {
    u8 unknown_00[0x1C];
    P01Vec3 value_1C;
    u8 unknown_28[0x0C];
    float value_34;
} P01ChildObject;

typedef struct P01ChildState {
    u8 *context;
    u8 value_04;
    u8 unknown_05[3];
    P01Vec3 value_08;
    P01Vec3 value_14;
    float value_20;
    s16 value_24;
    u16 value_26;
    P01ChildObject *object_28;
} P01ChildState;

typedef struct P01RootState {
    u8 *context;
    u32 unknown_04;
    u8 value_08;
} P01RootState;

typedef struct P01ExtendedRootState {
    u8 *context;
    u8 *value_04;
    u8 value_08;
} P01ExtendedRootState;

typedef struct P04RootState {
    u8 *context;
    u8 *pointer;
    u8 value_08;
} P04RootState;

typedef struct P04ListState {
    u8 *context;
    u8 *volatile pointer;
    u8 value_08;
    u8 unknown_09;
    s16 count;
} P04ListState;

typedef struct P01SixByteRecord {
    u8 bytes[6];
} P01SixByteRecord;

typedef struct P01F730State {
    u8 *context;
    u8 value_04;
    u8 unknown_05[3];
    P01Vec3 value_08;
    P01Vec3 value_14;
    float value_20;
    u8 value_24;
    u8 unknown_25;
    s16 value_26;
    s16 value_28;
    s16 value_2A;
    P01SixByteRecord *value_2C;
} P01F730State;

typedef struct P04ShortState {
    u8 *context;
    u8 unknown_04[4];
    u8 value_08;
} P04ShortState;

typedef struct P03LoopState {
    u8 *context;
    u8 *values;
    u8 first;
    u8 unknown_09;
    s16 index;
} P03LoopState;

extern SoundChannel D_800EB240, D_800EB290;

typedef struct C57cOffsetPair { s8 first, second; } C57cOffsetPair;

C57cOffsetPair g_func_0024C57C_offsets_9758[] = {
    { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 },
    { 1, -1 }, { 1, 1 }, { -1, -1 }, { -1, 1 },
};
C57cOffsetPair g_func_0024C57C_offsets_9768[] = { { -1, -1 }, { 1, 1 }, { 1, -1 }, { -1, 1 } };
SoundChannel *D_80209770[] = { &D_800EB240, &D_800EB290, 0, 0 };

/* The last record at 0x80209CCE crosses the original row boundary. */
/* Six-byte effect records share a word-aligned base. The tables between them supply timing and offset parameters. */
static P05FactoryRecord p01_data_80209780[] = { { 0x0029, 0x00, 0, 0x8000 }, { 0x002A, 0x00, 0, 0x8000 } };
static P05FactoryRecord p01_data_8020978C[] = { { 0x002B, 0x00, 0, 0x8000 }, { 0x002C, 0x00, 0, 0x4000 } };
static P05FactoryRecord p01_data_80209798[] = { { 0x002D, 0x42, 0, 0x8000 }, { 0x002E, 0x01, 0, 0x8000 } };
static P05FactoryRecord D_802097A4[] = { { 0x002F, 0x01, 0, 0x8000 }, { 0x0030, 0x42, 0, 0x8000 } };
static P05FactoryRecord D_802097B0[] = { { 0x0031, 0x41, 0, 0x8000 }, { 0x0032, 0x42, 0, 0x8000 } };
static P05FactoryRecord D_802097BC[] = { { 0x0033, 0x41, 0, 0x8000 }, { 0x0034, 0x00, 0, 0x8000 } };
static Func0025DAB0Input p01_data_802097C8 = { 10, 0, 1 };
static Func0025DAB0Input p01_data_802097D0 = { 5, 20, 2 };
static Func0025DAB0Input p01_data_802097D8 = { 5, 10, 2 };
static Func0025DAB0Input D_802097E0 = { 15, 0, 1 };
static Func0025DAB0Input D_802097E8 = { 5, 20, 2 };
static Func0025DAB0Input D_802097F0 = { 15, 0, 1 };
static Func0025DAB0Input D_802097F8 = { 5, 35, 2 };
static Func0025DAB0Input D_80209800 = { 3, 0, 1 };
static Func0025DAB0Input D_80209808 = { 3, 22, 2 };
static P01SixByteRecord p01_records_80209810[] = {
    { { 0x00, 0x38, 0x00, 0x00, 0x80, 0x00 } },
    { { 0x00, 0x39, 0x00, 0x00, 0x80, 0x00 } },
};
static P01SixByteRecord p01_records_8020981C[] = {
    { { 0x00, 0x3A, 0x00, 0x00, 0x80, 0x00 } },
    { { 0x00, 0x3B, 0x00, 0x00, 0x80, 0x00 } },
};
static P05FactoryRecord D_80209828[] = { { 0x003C, 0x00, 0, 0x8000 }, { 0x003D, 0x00, 0, 0x9800 } };
static P05FactoryRecord D_80209834[] = { { 0x003E, 0x42, 0, 0x9400 }, { 0x003F, 0x00, 0, 0x9C00 } };
static P05FactoryRecord D_80209840[] = { { 0x0040, 0x42, 0, 0x9400 }, { 0x0041, 0x00, 0, 0x8000 } };
static Func0025DAB0Input p01_data_8020984C = { 5, 20, 2 };
static Func0025DAB0Input p01_data_80209854 = { 5, 15, 2 };
static Func0025DAB0Input D_8020985C = { 10, 0, 1 };
static u8 D_80209864[] = { 0x08, 0x0C, 0x00, 0x22 };
static Func0025DAB0Input D_80209868 = { 5, 10, 2 };
static Func0025DAB0Input D_80209870 = { 10, 0, 1 };
static u8 D_80209878[] = { 0x0C, 0x09, 0x00, 0x22 };
static Func0025DAB0Input D_8020987C = { 5, 25, 2 };
static Func0025DAB0Input D_80209884 = { 5, 5, 1 };
static Func0025DAB0Input D_8020988C = { 5, 43, 2 };
static P05FactoryRecord p03_data_80209894[] = { { 0x0055, 0x01, 0, 0x8000 }, { 0x0056, 0x00, 0, 0x8000 } };
P05FactoryRecord p03_data_802098A0[] = { { 0x0057, 0x01, 0, 0x8000 }, { 0x0058, 0x01, 0, 0x8000 } };
static Func0025DAB0Input p03_data_802098AC = { 5, 0, 1 };
static Func0025DAB0Input p03_data_802098B4 = { 10, 30, 2 };
static Func0025DAB0Input p03_data_802098BC = { 10, 0, 1 };
static Func0025DAB0Input p03_data_802098C4 = { 10, 45, 2 };
static P01SixByteRecord p01_records_802098CC[] = {
    { { 0x00, 0x5F, 0x00, 0x00, 0x80, 0x00 } },
    { { 0x00, 0x5E, 0x00, 0x00, 0x80, 0x00 } },
};
static P05FactoryRecord p01_data_802098D8[] = { { 0x0060, 0x00, 0, 0x8000 }, { 0x0061, 0x02, 0, 0x8000 } };
static P05FactoryRecord D_802098E4[] = {
    { 0x0062, 0x00, 0, 0x8000 }, { 0x0063, 0x02, 0, 0x9400 },
    { 0x0064, 0x00, 0, 0x8000 }, { 0x0065, 0x00, 0, 0x8000 },
    { 0x0066, 0x00, 0, 0x8000 }, { 0x0067, 0x00, 0, 0x8000 },
    { 0x0068, 0x02, 0, 0x9400 }, { 0x0069, 0x02, 0, 0x8000 },
};
static P05FactoryRecord D_80209914[] = { { 0x006A, 0x00, 0, 0x8000 }, { 0x006B, 0x01, 0, 0x8000 } };
static Func0025DAB0Input p01_data_80209920 = { 5, 5, 1 };
static Func0025DAB0Input p01_data_80209928 = { 10, 37, 2 };
static Func0025DAB0Input p01_data_80209930 = { 5, 5, 1 };
static Func0025DAB0Input p01_data_80209938 = { 10, 47, 2 };
static Func0025DAB0Input D_80209940 = { 10, 0, 1 };
static Func0025DAB0Input D_80209948 = { 10, 54, 2 };
static Func0025DAB0Input D_80209950 = { 10, 0, 1 };
static Func0025DAB0Input D_80209958 = { 10, 29, 2 };
static Func0025DAB0Input D_80209960 = { 10, 0, 1 };
static Func0025DAB0Input D_80209968 = { 10, 37, 2 };
P05FactoryRecord D_80209970[] = {
    { 0x0072, 0x02, 0, 0x9C00 }, { 0x0073, 0x02, 0, 0x9C00 },
    { 0x0074, 0x02, 0, 0x9C00 }, { 0x0075, 0x42, 0, 0x8000 },
    { 0x0076, 0x42, 0, 0x8000 }, { 0x0079, 0x00, 0, 0x8000 },
};
P05FactoryRecord D_80209994[] = { { 0x007A, 0x41, 0, 0x8000 }, { 0x007B, 0x42, 0, 0x8000 } };
P05FactoryRecord D_802099A0[] = { { 0x007C, 0x02, 0, 0x9400 }, { 0x007D, 0x00, 0, 0x8000 } };
P05FactoryRecord D_802099AC[] = {
    { 0x007E, 0x00, 0, 0x8000 }, { 0x0080, 0x42, 0, 0x8000 },
    { 0x0081, 0x02, 0, 0x9400 }, { 0x0082, 0x00, 0, 0x8000 },
    { 0x0083, 0x00, 0, 0x8000 }, { 0x0084, 0x00, 0, 0x8000 },
    { 0x0085, 0x00, 0, 0x9C00 },
};
s16 D_802099D8[] = { 60, 31, 51, 14, 20, -1 };
s16 D_802099E4[] = { 15, 15, 9, 15 };
u8 D_802099EC[] = { 0x0A, 0xBE, 0x00, 0x00 };
s16 D_802099F0[] = { 6, 8 };
u16 D_802099F4[] = { 0x0016, 0x001B, 0x0017, 0x0000 };
s16 D_802099FC[] = { 55, 30, 20, -1 };
s16 D_80209A04[] = { 15, 15 };
u8 D_80209A08[] = { 0x08, 0x00, 0x0A, 0x82 };
u8 D_80209A0C[] = { 0x0A, 0xBE, 0x00, 0x00 };
s16 D_80209A10[] = { 4, 6 };
s16 D_80209A14[] = { 135, 20, 20, -1 };
s16 D_80209A1C[] = { 15, 15 };
u8 D_80209A20[] = { 0x0A, 0xB4, 0x00, 0x00 };
u8 D_80209A24[] = { 0x08, 0x09, 0x00, 0x22, 0x08, 0x09, 0x00, 0x22 };
s16 D_80209A2C[] = { 45, 30, 64, 12, 6, -1 };
s16 D_80209A38[] = { 15, 15, 11, 1 };
u8 D_80209A40[] = {
    0x0A, 0xB4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
P05FactoryRecord p01_data_80209A50[] = {
    { 0x008C, 0x00, 0, 0x8000 }, { 0x008D, 0x00, 0, 0x8000 },
    { 0x008E, 0x02, 0, 0x9400 }, { 0x008F, 0x00, 0, 0x8000 },
};
P05FactoryRecord p03_data_80209A68[] = {
    { 0x009C, 0x00, 0, 0x8000 }, { 0x009D, 0x01, 0, 0x8000 },
    { 0x009E, 0x02, 0, 0x8000 },
};
Func0025DAB0Input p01_data_80209A7C = { 9, 0, 1 };
Func0025DAB0Input p01_data_80209A84 = { 10, 17, 2 };
Func0025DAB0Input p01_data_80209A8C = { 10, 8, 2 };
Func0025DAB0Input p03_data_80209A94 = { 10, 10, 1 };
Func0025DAB0Input p03_data_80209A9C = { 10, 42, 2 };
P05FactoryRecord p01_data_80209AA4[] = { { 0x009F, 0x00, 0, 0x8000 }, { 0x00A0, 0x00, 0, 0x8000 } };
P05FactoryRecord p01_data_80209AB0[] = {
    { 0x00A1, 0x00, 0, 0x8000 }, { 0x00A2, 0x02, 0, 0x9000 },
    { 0x00A3, 0x02, 0, 0x9000 }, { 0x00A4, 0x00, 0, 0x9800 },
    { 0x00A5, 0x02, 0, 0x9400 }, { 0x00AD, 0x00, 0, 0x8000 },
};
Func0025DAB0Input p01_data_80209AD4 = { 9, 0, 1 };
Func0025DAB0Input p01_data_80209ADC = { 10, 23, 2 };
Func0025DAB0Input p01_data_80209AE4 = { 10, 24, 2 };
Func0025DAB0Input p03_data_80209AEC = { 10, 0, 1 };
Func0025DAB0Input p03_data_80209AF4 = { 10, 47, 2 };
P05FactoryRecord p01_data_80209AFC[] = { { 0x00AE, 0x00, 0, 0x8000 }, { 0x00AF, 0x00, 0, 0x9800 } };
P05FactoryRecord p01_data_80209B08[] = {
    { 0x00B0, 0x00, 0, 0x8000 }, { 0x00B1, 0x00, 0, 0x8000 },
    { 0x00B2, 0x42, 0, 0x8000 }, { 0x00B3, 0x00, 0, 0x8000 },
    { 0x00B4, 0x00, 0, 0x8000 }, { 0x00B5, 0x00, 0, 0x8000 },
    { 0x00B6, 0x00, 0, 0x8000 }, { 0x00B7, 0x01, 0, 0x8000 },
};
P05FactoryRecord p01_data_80209B38[] = { { 0x00B8, 0x62, 0, 0x8000 }, { 0x00B9, 0x00, 0, 0x8000 } };
P05FactoryRecord p01_data_80209B44[] = { { 0x00BA, 0x00, 0, 0x8000 }, { 0x00BB, 0x02, 0, 0x9400 } };
P05FactoryRecord p01_data_80209B50[] = { { 0x00BC, 0x00, 0, 0x8000 }, { 0x00BD, 0x00, 0, 0x9400 } };
P05FactoryRecord p03_data_80209B5C[] = { { 0x00BE, 0x00, 0, 0x8000 }, { 0x00BF, 0x02, 0, 0x8000 } };
Func0025DAB0Input p01_data_80209B68 = { 10, 5, 1 };
Func0025DAB0Input p01_data_80209B70 = { 10, 8, 2 };
Func0025DAB0Input p01_data_80209B78 = { 10, 19, 2 };
Func0025DAB0Input p01_data_80209B80 = { 5, 0, 1 };
u8 p01_data_80209B88[] = { 0x0A, 0x46, 0x00, 0x00 };
Func0025DAB0Input p01_data_80209B8C = { 10, 15, 2 };
Func0025DAB0Input p01_data_80209B94 = { 10, 15, 2 };
Func0025DAB0Input p03_data_80209B9C = { 10, 5, 1 };
u8 p03_data_80209BA4[] = { 0x0A, 0x22, 0x00, 0x00 };
Func0025DAB0Input p03_data_80209BA8 = { 10, 33, 2 };
P05FactoryRecord p01_data_80209BB0[] = {
    { 0x00C0, 0x02, 0, 0x8000 }, { 0x00C1, 0x02, 0, 0x8000 },
    { 0x00C2, 0x42, 0, 0x8000 }, { 0x00C3, 0x01, 0, 0x8000 },
    { 0x00C5, 0x02, 0, 0x8000 }, { 0x00C4, 0x02, 0, 0x9400 },
};
P05FactoryRecord p01_data_80209BD4[] = { { 0x00C6, 0x42, 0, 0x8000 }, { 0x00C7, 0x02, 0, 0x8000 } };
P05FactoryRecord D_80209BE0[] = {
    { 0x00C8, 0x01, 0, 0x8000 }, { 0x00C9, 0x02, 0, 0x8000 },
    { 0x00CA, 0x02, 0, 0x9400 }, { 0x00CB, 0x01, 0, 0x8000 },
    { 0x00CC, 0x02, 0, 0x8000 }, { 0x00CD, 0x02, 0, 0x9400 },
};
P05FactoryRecord p03_data_80209C04[] = { { 0x00CE, 0x00, 0, 0x8000 } };
Func0025DAB0Input p01_data_80209C0C = { 10, 5, 1 };
Func0025DAB0Input p01_data_80209C14 = { 10, 12, 2 };
Func0025DAB0Input p01_data_80209C1C = { 10, 5, 1 };
Func0025DAB0Input p01_data_80209C24 = { 10, 38, 2 };
Func0025DAB0Input D_80209C2C = { 10, 5, 1 };
Func0025DAB0Input D_80209C34 = { 10, 61, 2 };
Func0025DAB0Input D_80209C3C = { 10, 5, 1 };
Func0025DAB0Input D_80209C44 = { 10, 61, 2 };
Func0025DAB0Input p03_data_80209C4C = { 10, 5, 1 };
Func0025DAB0Input p03_data_80209C54 = { 10, 41, 2 };
P05FactoryRecord D_80209C5C[] = { { 0x00CF, 0x00, 0, 0x8000 }, { 0x00D0, 0x02, 0, 0x8000 } };
P05FactoryRecord D_80209C68[] = {
    { 0x00D1, 0x00, 0, 0x8000 }, { 0x00D2, 0x00, 0, 0x8000 },
    { 0x00D3, 0x02, 0, 0x8000 }, { 0x00D4, 0x02, 0, 0x9C00 },
    { 0x00D5, 0x02, 0, 0x9400 }, { 0x00D6, 0x00, 0, 0x8000 },
    { 0x00D7, 0x02, 0, 0x8000 }, { 0x00D8, 0x02, 0, 0x8000 },
};
P05FactoryRecord D_80209C98[] = {
    { 0x00D9, 0x02, 0, 0x9C00 }, { 0x00DA, 0x02, 0, 0x9400 },
    { 0x00DB, 0x00, 0, 0x8000 }, { 0x00DC, 0x02, 0, 0x8000 },
    { 0x00DD, 0x02, 0, 0x8000 }, { 0x00DE, 0x00, 0, 0x8000 },
};
P05FactoryRecord p03_data_80209CBC[] = {
    { 0x00DF, 0x02, 0, 0x9400 }, { 0x00E0, 0x02, 0, 0x8000 },
    { 0x00E1, 0x00, 0, 0x8000 }, { 0x00E2, 0x02, 0, 0x8000 },
};
Func0025DAB0Input D_80209CD4 = { 10, 5, 1 };
Func0025DAB0Input D_80209CDC = { 10, 7, 2 };
Func0025DAB0Input D_80209CE4 = { 10, 5, 1 };
Func0025DAB0Input D_80209CEC = { 10, 34, 2 };
Func0025DAB0Input D_80209CF4 = { 10, 5, 1 };
s16 D_80209CFC[] = { 4, 3, 4, 0 };
s16 D_80209D04[] = { 2, 1, 0, 3 };
Func0025DAB0Input D_80209D0C = { 10, 7, 2 };
Func0025DAB0Input D_80209D14 = { 10, 5, 1 };
Func0025DAB0Input D_80209D1C = { 10, 24, 2 };
Func0025DAB0Input D_80209D24 = { 10, 5, 1 };
s32 D_80209D2C[] = { 1, 2, 0, 3 };
Func0025DAB0Input D_80209D3C = { 10, 12, 2 };
Func0025DAB0Input p03_data_80209D44 = { 10, 5, 1 };
Func0025DAB0Input p03_data_80209D4C = { 10, 46, 2 };
P05BuilderSpec D_80209D54[] = {
    { 0x00E3, 0x00, 0, 0x8000 }, { 0x00E4, 0x00, 0, 0x8000 },
    { 0x00E5, 0x01, 0, 0x8000 }, { 0x00E6, 0x02, 0, 0x8000 },
    { 0x00E7, 0x00, 0, 0x8000 }, { 0x00E8, 0x02, 0, 0x8000 },
    { 0x00E9, 0x00, 0, 0x8000 }, { 0x00EA, 0x00, 0, 0x8000 },
    { 0x00EB, 0x02, 0, 0x9400 }, { 0x00EC, 0x00, 0, 0x8000 },
};
Func0025DAB0Input D_80209D90 = { 10, 5, 1 };
Func0025DAB0Input D_80209D98 = { 10, 61, 2 };
Func0025DAB0Input D_80209DA0 = { 10, 5, 1 };
Func0025DAB0Input D_80209DA8 = { 10, 77, 2 };
s16 D_80209DB0[] = { 34, 5, 15, -1 };
s16 D_80209DB8[] = { 5, 10 };
Func0025DAB0Input D_80209DBC = { 10, 5, 1 };
Func0025DAB0Input D_80209DC4 = { 10, 23, 2 };
s16 D_80209DCC[] = { 34, 5, 15, -1 };
s16 D_80209DD4[] = { 5, 10 };
Func0025DAB0Input D_80209DD8 = { 10, 5, 1 };
Func0025DAB0Input D_80209DE0 = { 10, 23, 2 };
Func0025DAB0Input p03_data_80209DE8 = { 10, 5, 1 };
Func0025DAB0Input p03_data_80209DF0 = { 10, 32, 2 };
static u16 s_pad_80209DF6 = 0;
static u8 s_pad_80209DF8[8] = { 0 };
P05FactoryRecord D_80209E00[] = {
    { 0x00F9, 0x02, 0, 0x8000 }, { 0x00FA, 0x02, 0, 0x8000 },
    { 0x00FB, 0x02, 0, 0x8000 }, { 0x00FC, 0x00, 0, 0x8000 },
    { 0x00FD, 0x00, 0, 0x8000 }, { 0x00FE, 0x02, 0, 0x8000 },
    { 0x00FF, 0x00, 0, 0x8000 }, { 0x0100, 0x02, 0, 0x8000 },
    { 0x0101, 0x02, 0, 0x9400 }, { 0x0102, 0x02, 0, 0x8000 },
    { 0x0103, 0x02, 0, 0x9400 }, { 0x0104, 0x00, 0, 0x9800 },
    { 0x0105, 0x02, 0, 0x9800 }, { 0x0106, 0x00, 0, 0x8000 },
    { 0x0107, 0x02, 0, 0x8000 }, { 0x0108, 0x01, 0, 0x8000 },
    { 0x0109, 0x02, 0, 0x8000 }, { 0x010A, 0x00, 0, 0x8000 },
    { 0x010B, 0x02, 0, 0x8000 }, { 0x010C, 0x02, 0, 0x8000 },
    { 0x010D, 0x02, 0, 0x8000 }, { 0x010E, 0x02, 0, 0x9400 },
    { 0x010F, 0x02, 0, 0x8000 }, { 0x0110, 0x01, 0, 0x8000 },
    { 0x0111, 0x02, 0, 0x8000 }, { 0x0112, 0x00, 0, 0x8000 },
    { 0x0113, 0x01, 0, 0x8000 }, { 0x0114, 0x02, 0, 0x8000 },
    { 0x0115, 0x00, 0, 0x8000 }, { 0x0116, 0x02, 0, 0x8000 },
    { 0x0117, 0x00, 0, 0x8000 }, { 0x0118, 0x02, 0, 0x8000 },
    { 0x0119, 0x00, 0, 0x8000 }, { 0x011A, 0x00, 0, 0x8000 },
    { 0x011B, 0x00, 0, 0x8000 }, { 0x011C, 0x02, 0, 0x8000 },
    { 0x011D, 0x01, 0, 0x8000 }, { 0x011E, 0x00, 0, 0x8000 },
    { 0x011F, 0x00, 0, 0x8000 }, { 0x0120, 0x00, 0, 0x8000 },
    { 0x00F8, 0x00, 0, 0x8000 }, { 0x00F7, 0x00, 0, 0x8000 },
    { 0x0121, 0x00, 0, 0x8000 }, { 0x0122, 0x02, 0, 0x8000 },
    { 0x0123, 0x41, 0, 0x8000 }, { 0x0124, 0x02, 0, 0x9400 },
    { 0x0125, 0x02, 0, 0x8000 }, { 0x0126, 0x00, 0, 0x8000 },
    { 0x0127, 0x00, 0, 0x8000 }, { 0x0128, 0x00, 0, 0x8000 },
    { 0x0129, 0x00, 0, 0x8000 }, { 0x012A, 0x02, 0, 0x8000 },
    { 0x012B, 0x01, 0, 0x8000 }, { 0x012C, 0x12, 0, 0x8000 },
    { 0x012D, 0x00, 0, 0x8000 }, { 0x012E, 0x02, 0, 0x8000 },
    { 0x012F, 0x00, 0, 0x8000 }, { 0x0130, 0x02, 0, 0x8000 },
    { 0x0131, 0x02, 0, 0x9400 }, { 0x0132, 0x02, 0, 0x8000 },
    { 0x0133, 0x00, 0, 0x9C00 }, { 0x0134, 0x42, 0, 0x8000 },
    { 0x0135, 0x00, 0, 0x9C00 }, { 0x0136, 0x02, 0, 0x9400 },
    { 0x0137, 0x02, 0, 0x8000 }, { 0x0138, 0x41, 0, 0x8000 },
    { 0x0139, 0x41, 0, 0x8000 }, { 0x013A, 0x02, 0, 0x8000 },
    { 0x013B, 0x02, 0, 0x8000 }, { 0x013C, 0x41, 0, 0x8000 },
    { 0x013D, 0x02, 0, 0x9400 }, { 0x013E, 0x00, 0, 0x8000 },
    { 0x013F, 0x42, 0, 0x8000 },
};
float p06_data_80209FB8[][2] = { { 23.0f, 4.0f }, { 13.0f, 9.5f }, { 17.5f, -9.0f } };
s16 p06_data_80209FD0[] = { 4, 2 };
u8 D_80209FD4[] = { 0x01, 0x11, 0x00, 0x00 };
u8 D_80209FD8[] = { 0x08, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00 };
P05FactoryRecord D_80209FE0[] = {
    { 0x0140, 0x00, 0, 0x8000 }, { 0x0141, 0x02, 0, 0x8000 },
    { 0x0142, 0x02, 0, 0x9400 }, { 0x0143, 0x00, 0, 0x8000 },
    { 0x0144, 0x82, 0, 0x8000 }, { 0x0145, 0x82, 0, 0x8000 },
    { 0x0146, 0x00, 0, 0x8000 }, { 0x0147, 0x02, 0, 0x8000 },
    { 0x0148, 0x02, 0, 0x8000 }, { 0x0149, 0x02, 0, 0x9400 },
};
P05FactoryRecord D_8020A01C[] = {
    { 0x014A, 0x02, 0, 0x9400 }, { 0x014B, 0x02, 0, 0x8000 },
    { 0x014C, 0x00, 0, 0x8000 }, { 0x014D, 0x82, 0, 0x8000 },
};
P05FactoryRecord D_8020A034[] = {
    { 0x014E, 0x00, 0, 0x8000 }, { 0x014F, 0x00, 0, 0x8000 },
    { 0x0150, 0x02, 0, 0x9400 }, { 0x0151, 0x82, 0, 0x8000 },
    { 0x0152, 0x02, 0, 0x9400 }, { 0x0153, 0x00, 0, 0x8000 },
    { 0x0154, 0x02, 0, 0x8000 }, { 0x0155, 0x82, 0, 0x8000 },
    { 0x0156, 0x02, 0, 0x9400 }, { 0x0157, 0x00, 0, 0x8000 },
    { 0x0158, 0x02, 0, 0x8000 }, { 0x0159, 0x02, 0, 0x9400 },
};
P05FactoryRecord D_8020A07C[] = {
    { 0x015A, 0x02, 0, 0x9400 }, { 0x015B, 0x02, 0, 0x8000 },
    { 0x015C, 0x02, 0, 0x9400 }, { 0x015D, 0x00, 0, 0x8000 },
};
P05FactoryRecord D_8020A094[] = {
    { 0x015E, 0x00, 0, 0x9C00 }, { 0x015F, 0x00, 0, 0x9C00 },
    { 0x0160, 0x00, 0, 0x9C00 }, { 0x0161, 0x00, 0, 0x9C00 },
    { 0x0162, 0x00, 0, 0x8000 }, { 0x0163, 0x02, 0, 0x8000 },
    { 0x0164, 0x01, 0, 0x8000 }, { 0x0165, 0x01, 0, 0x8000 },
    { 0x0166, 0x02, 0, 0x8000 }, { 0x0167, 0x00, 0, 0x8000 },
    { 0x0168, 0x02, 0, 0x8000 }, { 0x0169, 0x02, 0, 0x8000 },
    { 0x016A, 0x00, 0, 0x8000 }, { 0x016B, 0x02, 0, 0x8000 },
    { 0x016C, 0x00, 0, 0x8000 }, { 0x016D, 0x02, 0, 0x9400 },
    { 0x016E, 0x02, 0, 0x8000 }, { 0x016F, 0x02, 0, 0x9400 },
};
P05FactoryRecord D_8020A100[] = {
    { 0x0170, 0x00, 0, 0x8000 }, { 0x0171, 0x00, 0, 0x8000 },
    { 0x0172, 0x02, 0, 0x8000 }, { 0x0173, 0x02, 0, 0x8000 },
};
P05FactoryRecord D_8020A118[] = { { 0x0174, 0x02, 0, 0x9400 }, { 0x0175, 0x00, 0, 0x9C00 } };
P05FactoryRecord D_8020A124[] = {
    { 0x0176, 0x00, 0, 0x8000 }, { 0x0177, 0x01, 0, 0x8000 },
    { 0x0178, 0x02, 0, 0x8000 }, { 0x0179, 0x02, 0, 0x8000 },
};
s16 D_8020A13C[] = { 21, 10, 10, -1 };
s16 D_8020A144[] = { 5, 5 };
s16 D_8020A148[] = { 4, 5, 25, 0 };
s16 D_8020A150[] = { 24, 2, 20, -1 };
s16 D_8020A158[] = { 1, 15 };
u8 D_8020A15C[] = { 0x06, 0x00, 0x1E, 0x43 };
s16 D_8020A160[] = { 20, 18, 13, -1 };
s16 D_8020A168[] = { 13, 8, 0, 0 };

/* Scalar context stores keep the write ahead of the shared pointer load. */
extern u8 *p01_context_80220F68;
extern u8 *p01_pointer_80220F6C;
extern const double p01_double_8020A240;
/* This access view retains the two observed shared-pointer loads. */
extern u8 *volatile D_80220F6C;
extern u8 p01_byte_80220F6D;
extern P01SixByteRecord *p01_pointer_80220F70;

extern u32 func_00022e60(void);
extern float func_001FF7EC(s16, s16);
extern s32 func_00251FF8(u16, u8 *);

s32 func_0024EA70(u32 command, void *payload)
{
    u16 message = (u16)command;
    P01ChildState *state = payload;
    P01Vec3 initial;
    P01Vec3 emitted;
    P01ChildObject *object;
    s16 remainder;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->context = p01_context_80220F68;
        state->value_04 = *(u8 *)&p01_pointer_80220F6C;
        func_0024C204(state->context, &state->value_08, 0x20);
        func_0024BF04(state->value_04, &initial, 0);
        func_0024C7A4(&state->value_14, &initial, &state->value_08);
        state->value_20 = func_0025EF78(&state->value_14);
        func_0025EFC8(&state->value_14);
        state->value_24 = 0x1C;
        state->value_26 = 0;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024D180(&state->value_08, p01_data_80209780);
        func_0024E9BC(0, state->context[0], 0x27);
        func_0025DB00(state->context, &p01_data_802097C8);
        func_00262C64(0xA, 0x1001);
        break;
    case 0x1001:
        state->object_28 = func_0024E510(&state->value_08, &p01_data_8020978C[1]);
        func_00262C64(8, 0x1002);
        break;
    case 0x1002:
        object = state->object_28;
        if (--state->value_24 < 0) {
            state->value_24 = 0;
        }
        object->value_1C.x += (float)state->value_24 * state->value_14.x;
        object->value_1C.y += (float)state->value_24 * state->value_14.y;
        object->value_1C.z += (float)state->value_24 * state->value_14.z;
        state->value_20 -= (float)state->value_24;
        func_0026CCB4(object->value_1C.x, object->value_1C.y,
                      object->value_1C.z, 0xFF);
        if (state->value_20 < (float)state->value_24) {
            func_00262C80();
            func_00262830(0x1003);
            break;
        }
        if ((state->value_26++ & 1) == 0) {
            s32 paritySign;

            emitted.x = object->value_1C.x;
            emitted.y = object->value_1C.y;
            emitted.z = object->value_1C.z;
            /* This consumer interprets the returned word as signed. */
            remainder = (s16)((s32)func_00022e60() % 7);
            /* Keep the integer multiplier at +1 for odd values and -1 for even values. */
            paritySign = -((remainder & 1) == 0) | 1;
            emitted.z += (float)(paritySign * remainder);
            func_0024D180(&emitted, p01_data_8020978C);
        }
        break;
    case 0x1003: {
        P01ChildObject *current = state->object_28;

        if ((current->value_34 -= p01_double_8020A240) < 0.0f) {
            current->value_34 = 0.0f;
            func_002623C4(state->object_28);
            func_00262830(0x1004);
        }
        break;
    }
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

/* Initialization reads a pointer at 0x80220F6C. The child handoff writes
 * only its first byte. These accesses establish no further layout. */
s32 func_0024EE08(u16 message, P01RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_08 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        *(u8 *)&p01_pointer_80220F6C = state->value_08;
        func_00262AB0((void *)func_0024EA70);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, &p01_data_80209780[1]);
        func_0024E9BC(0, state->context[0], 0x28);
        func_0025CAF0(state->value_08, 8, 5);
        func_0025DAB0(state->value_08, &p01_data_802097D0);
        func_00262C64(0x1C, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024EF74(u16 message, P01ExtendedRootState *state)
{
    P01Vec3 positions[4];
    u8 *value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        value = p01_pointer_80220F6C;
        state->value_04 = value;
        state->value_08 = *value;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        *(u8 *)&p01_pointer_80220F6C = state->value_08;
        func_00262AB0((void *)func_0024EA70);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, &p01_data_80209780[1]);
        func_0024E9BC(0, state->context[0], 0x2A);
        func_0025CAF0(state->value_08, 8, 5);
        func_00262C64(0xE, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_08, &p01_data_80209798[1]);
        func_00262C64(0x12, 0x1004);
        break;
    case 0x1004:
        func_0024C57C(state->value_08, positions, 0);
        func_0024DFCC(positions, p01_data_80209798, 4);
        func_0025CB60((u32)(state->value_04 + 1), 3, 5);
        func_0025DAB0(state->value_08, &p01_data_802097D8);
        func_00262C64(0x13, 0x1005);
        break;
    case 0x1005:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024F174(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_802097A4);
        func_0024E9BC(0, state->context[0], 0x2B);
        func_0025DAB0(state->value_08, &D_802097E0);
        func_00262C64(0x18, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, &D_802097A4[1]);
        func_00262C64(5, 0x1003);
        break;
    case 0x1003:
        func_0024DC20(state->value_08, (struct Dc20InputRecord *)(D_802097B0), 0);
        func_0025CAF0(state->value_08, 5, 5);
        func_0025CB60((u32)(state->pointer + 1), 10, 0);
        func_0025DAB0(state->value_08, &D_802097E8);
        func_00262C64(0x1D, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024F334(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_802097A4);
        func_0024E9BC(0, state->context[0], 0x2C);
        func_0025DAB0(state->value_08, &D_802097F0);
        func_00262C64(0x18, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, &D_802097B0[1]);
        func_00262C64(5, 0x1003);
        break;
    case 0x1003:
        func_0024DC20(state->value_08, (struct Dc20InputRecord *)(D_802097BC), 0);
        func_0025CAF0(state->value_08, 10, 5);
        func_0025CB60((u32)(state->pointer + 1), 15, 0);
        func_0025DAB0(state->value_08, &D_802097F8);
        func_00262C64(0x2C, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024F4F4(u16 message, P04ListState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100: {
        u8 first;
        u8 *base;

        *(u8 **)state = p01_context_80220F68;
        state->pointer = D_80220F6C;
        first = *D_80220F6C;
        base = state->pointer;
        /* Capture the byte before potentially aliasing state writes. */
        state->count = 0;
        state->value_08 = first;
        if (*base != 0xFF) {
            s32 end = 0xFF;
            u8 *cursor = base;
            do {
                cursor++;
                state->count++;
            } while (*cursor != end);
        }
        func_00262830(0x1000);
        break;
    }
    case 0x1000: {
        s16 next = state->count == 1 ? 0x1001 : 0x1002;

        state->count = 0;
        func_0025C8A4(state->context);
        func_00262C64(-1, next);
        break;
    }
    case 0x1001:
        func_0024DA10(state->value_08, &D_802097BC[1]);
        func_0024E9BC((s32)&D_800EB240, state->context[0], 0x2D);
        func_0025CAF0(state->value_08, 8, 5);
        func_0025DAB0(state->value_08, &D_80209800);
        func_0025DAB0(state->value_08, &D_80209808);
        func_00262C64(0x1C, 0x1003);
        break;
    case 0x1002: {
        u8 value = state->pointer[state->count];

        if (value != 0xFF) {
            func_0024DA10(value, &D_802097BC[1]);
            func_0024E8DC(state->context[0], 0x2D);
            func_0025CAF0(value, 8, 5);
        }
        if (state->pointer[++state->count] == 0xFF) {
            func_00262C64(0x1C, 0x1003);
        } else {
            func_00262C64(5, 0x1002);
        }
        break;
    }
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024F730(u32 command, void *payload)
{
    u16 message = (u16)command;
    P01F730State *state = payload;
    P01Vec3 initial;
    P01Vec3 *point;
    s16 index;
    s16 noise;
    u16 next;
    s32 alpha;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_04 = *(u8 *)&p01_pointer_80220F6C;
        state->value_24 = p01_byte_80220F6D;
        state->value_2C = p01_pointer_80220F70;
        if (state->value_24 & 1) {
            state->value_2A = 3;
            state->value_26 = 0x26;
        } else {
            state->value_2A = 1;
            state->value_26 = 0x13;
        }
        state->value_28 = 1;
        func_0024C204(state->context, &state->value_08, 0);
        func_0024BF04(state->value_04, &initial, 0);
        func_0024C7A4(&state->value_14, &initial, &state->value_08);
        state->value_20 = func_0025EF78(&state->value_14);
        func_0025EFC8(&state->value_14);
        func_00262830(0x1000);
        break;
    case 0x1000:
        if (state->value_24 & 1) {
            noise = 0;
            index = 0;
        } else {
            index = state->value_28 % 2;
            noise = (s32)func_00022e60() % 10;
        }
        point = func_0024CDD8(&state->value_2C[index]);
        point->x = state->value_08.x
            + (float)(state->value_26 * state->value_28) * state->value_14.x
            + (float)noise;
        point->z = state->value_08.z
            + (float)(state->value_26 * state->value_28) * state->value_14.z
            + (float)noise;
        point->y = func_001FF7EC((s16)point->x, (s16)point->z);
        state->value_28++;
        next = 0x1000;
        if ((state->value_20 -= (float)state->value_26) <= (float)state->value_26) {
            next = 0x1001;
        }
        if (state->value_24 & 1) {
            alpha = state->value_28 * 255 / 4;
            if (alpha > 255) {
                alpha = 255;
            }
            func_0026CCB4(point->x, point->y, point->z, (s16)alpha);
        }
        func_00262C64(state->value_2A, next);
        break;
    case 0x1001:
        func_00262C80();
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024FA70(u16 message, P01RootState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_08 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        value = state->value_08;
        p01_byte_80220F6D = 1;
        p01_pointer_80220F70 = p01_records_80209810;
        *(u8 *)&p01_pointer_80220F6C = value;
        func_00262AB0((void *)func_0024F730);
        func_0024E9BC(0, state->context[0], 0x31);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, &p01_records_80209810[1]);
        func_0024E9BC(0, state->context[0], 0x32);
        func_0025CAF0(state->value_08, 5, 0xA);
        func_0025DAB0(state->value_08, &p01_data_8020984C);
        func_00262C64(0x1C, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024FC0C(u16 message, P01ExtendedRootState *state)
{
    P01Vec3 positions[4];
    u8 *value;
    u8 byte;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        value = p01_pointer_80220F6C;
        state->value_04 = value;
        state->value_08 = *value;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        byte = state->value_08;
        p01_byte_80220F6D = 1;
        p01_pointer_80220F70 = p01_records_8020981C;
        *(u8 *)&p01_pointer_80220F6C = byte;
        func_00262AB0((void *)func_0024F730);
        func_0024E9BC(0, state->context[0], 0x33);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, &p01_records_80209810[1]);
        func_0024E9BC(0, state->context[0], 0x34);
        func_0025CAF0(state->value_08, 5, 0xA);
        func_00262C64(0x14, 0x1003);
        break;
    case 0x1003:
        func_0024C57C(state->value_08, positions, 0);
        func_0024DFCC(positions, &p01_records_8020981C[1], 4);
        func_0025CB60((u32)(state->value_04 + 1), 5, 0xA);
        func_0025DAB0(state->value_08, &p01_data_80209854);
        func_00262C64(0x14, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024FE10(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_80209828);
        func_0024E9BC(0, state->context[0], 0x35);
        func_0025DAB0(state->value_08, &D_8020985C);
        func_00262C64(0x35, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, &D_80209828[1]);
        func_0025D678(D_80209864);
        func_00262C64(0xC, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_08, D_80209834);
        func_0025CAF0(state->value_08, 3, 5);
        func_0025CB60((u32)(state->pointer + 1), 8, 2);
        func_0025DAB0(state->value_08, &D_80209868);
        func_00262C64(0x10, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_0024FFD8(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_80209828);
        func_0024E9BC(0, state->context[0], 0x36);
        func_0025DAB0(state->value_08, &D_80209870);
        func_00262C64(0x35, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, &D_80209834[1]);
        func_0025D678(D_80209878);
        func_00262C64(9, 0x1003);
        break;
    case 0x1003:
        func_0024DA10(state->value_08, D_80209840);
        func_0025CAF0(state->value_08, 3, 5);
        func_0025CB60((u32)(state->pointer + 1), 8, 0);
        func_0025DAB0(state->value_08, &D_8020987C);
        func_00262C64(0x21, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002501A0(u16 message, P04ShortState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_08 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, &D_80209840[1]);
        func_0024E9BC(0, state->context[0], 0x37);
        func_0025CAF0(state->value_08, 0x1E, 0xF);
        func_0025DAB0(state->value_08, &D_80209884);
        func_0025DAB0(state->value_08, &D_8020988C);
        func_00262C64(0x31, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002502DC(u16 message, P03LoopState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->first = state->values[0];
        state->index = 0;
        if ((s16)func_0024BCA0(state->values[0]) != 0) {
            state->index++;
        }
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0025DAB0(state->first, &p03_data_802098AC);
        func_00262830(0x1002);
        /* fall through */
    case 0x1002:
        value = state->values[state->index];
        if (value != 0xFF) {
            func_0024DA10(value, p03_data_80209894);
            func_0024E9BC(0, state->context[0], 0x45);
            func_0025CAF0(value, 5, 0x14);
            func_0024E898(value, 0xFF);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025DAB0(value, &p03_data_802098B4);
            func_00262C64(0x2A, 0x1003);
        } else {
            func_00262C64(0xF, 0x1002);
        }
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002504C4(u16 message, P03LoopState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->values = p01_pointer_80220F6C;
        state->first = state->values[0];
        state->index = 0;
        if ((s16)func_0024BCA0(state->first) != 0) {
            state->index++;
        }
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->first, &p03_data_80209894[1]);
        func_0024E9BC(0, state->context[0], 0x47);
        func_0025DAB0(state->first, &p03_data_802098BC);
        func_00262C64(0x30, 0x1002);
        break;
    case 0x1002:
        value = state->values[state->index];
        if (value != 0xFF) {
            func_0024DA10(value, p03_data_802098A0);
            *(u8 *)&p01_context_80220F68 = value;
            func_00262AB0((void *)func_00251FF8);
            func_0024E9BC(0, state->context[0], 0x45);
            func_0025CAF0(value, 5, 0x14);
            func_0024E898(value, 0xFF);
        }
        state->index++;
        if (state->values[state->index] == 0xFF) {
            func_0025DAB0(value, &p03_data_802098C4);
            func_00262C64(0x39, 0x1003);
        } else {
            func_00262C64(0xF, 0x1002);
        }
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002506EC(u16 message, P01RootState *state)
{
    u8 value;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_08 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        value = state->value_08;
        p01_byte_80220F6D = 2;
        p01_pointer_80220F70 = p01_records_802098CC;
        *(u8 *)&p01_pointer_80220F6C = value;
        func_00262AB0((void *)func_0024F730);
        func_0024E9BC(0, state->context[0], 0x49);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA10(state->value_08, p01_data_802098D8);
        func_0024E9BC(0, state->context[0], 0x4A);
        func_0025CAF0(state->value_08, 0xA, 5);
        func_0025DAB0(state->value_08, &p01_data_80209920);
        func_0025DAB0(state->value_08, &p01_data_80209928);
        func_00262C64(0x30, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00250898(u16 message, P01ExtendedRootState *state)
{
    u8 value;
    u8 *pointer;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        pointer = p01_pointer_80220F6C;
        state->value_04 = pointer;
        state->value_08 = *pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        p01_context_80220F68 = state->context;
        value = state->value_08;
        p01_byte_80220F6D = 2;
        p01_pointer_80220F70 = p01_records_802098CC;
        *(u8 *)&p01_pointer_80220F6C = value;
        func_00262AB0((void *)func_0024F730);
        func_0024E9BC(0, state->context[0], 0x4B);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024DA50(state->value_08, &p01_data_802098D8[1]);
        func_0024E9BC(0, state->context[0], 0x4C);
        func_0025CAF0(state->value_08, 0xA, 0xA);
        func_0025CB60((u32)(state->value_04 + 1), 0x1E, 0);
        func_0025DAB0(state->value_08, &p01_data_80209930);
        func_0025DAB0(state->value_08, &p01_data_80209938);
        func_00262C64(0x3A, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00250A5C(u16 message, P04RootState *state)
{
    P01Vec3 positions[4];

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024E490(state->value_08, (const u8 *)D_802098E4, 2);
        func_0024E9BC((s32)&D_800EB240, state->context[0], 0x4D);
        func_0025DAB0(state->value_08, &D_80209940);
        func_00262C64(0xB, 0x1002);
        break;
    case 0x1002:
        func_0024C57C(state->value_08, positions, 0);
        func_0024D180(&positions[0], &D_802098E4[4]);
        func_0024D180(&positions[1], &D_802098E4[2]);
        func_0024D180(&positions[2], &D_802098E4[3]);
        func_0024D180(&positions[3], &D_802098E4[5]);
        func_0025CAF0(state->value_08, 0xF, 0);
        func_0025CB60((u32)(state->pointer + 1), 0xA, 0);
        func_0025DAB0(state->value_08, &D_80209948);
        func_00262C64(0x41, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00250C24(u16 message, P04RootState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        state->value_08 = *state->pointer;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024DA10(state->value_08, D_802098E4);
        func_0024DA10(state->value_08, &D_802098E4[6]);
        func_0024E9BC(0, state->context[0], 0x4E);
        func_0025DAB0(state->value_08, &D_80209950);
        func_00262C64(0xB, 0x1002);
        break;
    case 0x1002: {
        P01Vec3 positions[4];
        s16 positionIndex;

        func_0024C57C(state->value_08, positions, 0);
        func_0024D180(&positions[0], &D_802098E4[4]);
        func_0024D180(&positions[1], &D_802098E4[2]);
        func_0024D180(&positions[2], &D_802098E4[3]);
        func_0024D180(&positions[3], &D_802098E4[5]);
        func_0025CAF0(state->value_08, 0xF, 0);
        for (positionIndex = 0; positionIndex < 4; positionIndex++) {
            s16 value = func_0024C2F8(&positions[positionIndex]);

            if (value != -1) {
                s16 index;

                for (index = 1; state->pointer[index] != (u8)value; index++) {
                }
                func_0025CAF0(state->pointer[index], 0xA, 0);
            }
        }
        func_00262C64(0x1A, 0x1003);
        break;
    }
    case 0x1003: {
        P01Vec3 positions[4];
        s16 positionIndex;

        func_0024C57C(state->value_08, positions, 1);
        func_0024DA50(state->value_08, &D_802098E4[7]);
        for (positionIndex = 0; positionIndex < 4; positionIndex++) {
            s16 value = func_0024C2F8(&positions[positionIndex]);

            if (value != -1) {
                s16 index;

                for (index = 1; state->pointer[index] != (u8)value; index++) {
                }
                func_0025CAF0(state->pointer[index], 0xA, 0);
            }
        }
        func_0025DAB0(state->value_08, &D_80209958);
        func_00262C64(0x28, 0x1004);
        break;
    }
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00250F9C(u16 message, P04ShortState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->value_08 = *p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1001);
        break;
    case 0x1001:
        func_0024E490(state->value_08, (const u8 *)D_80209914, 2);
        func_0024E9BC((s32)&D_800EB240, state->context[0], 0x4F);
        func_0025CAF0(state->value_08, 0x19, 5);
        func_0025DAB0(state->value_08, &D_80209960);
        func_0025DAB0(state->value_08, &D_80209968);
        func_00262C64(0x30, 0x1002);
        break;
    case 0x1002:
        func_002628E4(0x101);
        break;
    }
    return 0;
}
