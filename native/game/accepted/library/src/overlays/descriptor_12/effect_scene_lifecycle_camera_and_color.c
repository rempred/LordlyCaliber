/*
 * Set up and release the effect runtime. Each frame, func_0025FCB4
 * updates camera matrices, tasks, objects and scene colors.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/battle_scene_color.h"
#include "game/effect_math_e04.h"
#include "game/effect_runtime_e03.h"
#include "game/loader_scene.h"

typedef struct {
    float x;
    float y;
    float z;
} E01Vec3;

extern float D_801D0710;
extern float D_801D0720;
extern float D_801D072C;
extern float D_801D0704;
extern float D_801D0730;
extern float D_801D083C;
extern float D_801D0700;
extern float D_80220E90[4][4];
extern float D_80220E20[4][4];
extern float D_80220FF0[16];
extern float D_80220EE0[16];
float D_80220F28[16];
E01Vec3 D_80220ED0;
extern u16 D_80220E70[15];
extern u8 D_801CEAA8;
extern u8 D_801CEAA9;
extern u8 D_801CEAAA;
extern u8 D_801CEAAB;
extern u8 D_801CEAAC;
extern u8 D_801CEAAD;
extern u8 D_801CEAAE;
extern u16 D_80220E60[6];
extern u32 D_8020A2D4;

extern void func_00022720(float matrix[4][4], u16 *normalization, float fovy,
                   float aspect, float near, float far, float scale);
extern void func_00020d40(float matrix[4][4], float ex, float ey, float ez,
                   float ax, float ay, float az, float ux, float uy, float uz);
extern void func_00260420(void);
extern void func_00260DA0(void);
extern void func_00263690(void);
extern void func_00263190(void);
extern void func_00263708(void);
extern void func_00260DDC(void);
extern void func_00260580(void);
extern void func_00263400(s16 code, u8 *first, u8 *second, u8 *third);
extern void func_0026372C(void);
extern void func_002631CC(void);
extern void bzero(void *memory, s32 bytes);

void func_0025FE4C(void);
static void func_0025FEB4(void);
static void func_00260264(void);
static void func_00260270(void);

void func_0025F7F0(void)
{
}

void func_0025F7F8(void)
{
}

static void func_0025F800(void)
{
    float basis[9];
    u16 normalization;
    float *destination;
    float *source;
    s32 i;

    func_00022720(D_80220E90, &normalization, D_801D0710,
                  1.3333333730697632f, 1.0f, 4000.0f, 1.0f);
    func_00020d40(D_80220E20, D_801D0720, D_801D072C, D_801D0704,
                  D_801D0730, D_801D083C, D_801D0700, 0.0f, 1.0f, 0.0f);

    basis[3] = 0.0f;
    basis[4] = 1.0f;
    basis[5] = 0.0f;
    basis[6] = D_801D0720 - D_801D0730;
    basis[7] = D_801D072C - D_801D083C;
    basis[8] = D_801D0704 - D_801D0700;
    func_0025EEF8((E01Vec3 *)&basis[3], (E01Vec3 *)&basis[6], (E01Vec3 *)basis);
    func_0025EEF8((E01Vec3 *)&basis[6], (E01Vec3 *)basis, (E01Vec3 *)&basis[3]);
    func_0025EFC8((E01Vec3 *)basis);
    func_0025EFC8((E01Vec3 *)&basis[3]);
    func_0025EFC8((E01Vec3 *)&basis[6]);

    i = 0;
    destination = D_80220FF0;
    source = basis;
    for (; i < 15; i++, destination++) {
        if (((i & 3) == 3) | (i >= 12)) {
            *destination = 0.0f;
        } else {
            *destination = *source++;
        }
    }
    D_80220FF0[i] = 1.0f;

    basis[3] = 0.0f;
    basis[4] = 1.0f;
    basis[5] = 0.0f;
    D_80220ED0.x = basis[6];
    D_80220ED0.y = basis[7];
    D_80220ED0.z = basis[8];
    basis[6] = D_801D0720 - D_801D0730;
    basis[7] = D_801D072C - D_801D083C;
    basis[8] = D_801D0704 - D_801D0700;
    func_0025EEF8((E01Vec3 *)&basis[3], (E01Vec3 *)&basis[6], (E01Vec3 *)basis);
    func_0025EEF8((E01Vec3 *)basis, (E01Vec3 *)&basis[3], (E01Vec3 *)&basis[6]);
    func_0025EFC8((E01Vec3 *)basis);
    func_0025EFC8((E01Vec3 *)&basis[6]);

    i = 0;
    destination = D_80220EE0;
    source = basis;
    for (; i < 15; i++, destination++) {
        if (((i & 3) == 3) | (i >= 12)) {
            *destination = 0.0f;
        } else {
            *destination = *source++;
        }
    }
    D_80220EE0[i] = 1.0f;

    basis[3] = 0.0f;
    basis[4] = 1.0f;
    basis[5] = 0.0f;
    basis[6] = D_801D0730 - D_801D0720;
    basis[7] = D_801D083C - D_801D072C;
    basis[8] = D_801D0700 - D_801D0704;
    func_0025EEF8((E01Vec3 *)&basis[3], (E01Vec3 *)&basis[6], (E01Vec3 *)basis);
    func_0025EEF8((E01Vec3 *)basis, (E01Vec3 *)&basis[3], (E01Vec3 *)&basis[6]);
    func_0025EFC8((E01Vec3 *)basis);
    func_0025EFC8((E01Vec3 *)&basis[6]);

    i = 0;
    destination = D_80220F28;
    source = basis;
    for (; i < 15; i++, destination++) {
        if (((i & 3) == 3) | (i >= 12)) {
            *destination = 0.0f;
        } else {
            *destination = *source++;
        }
    }
    D_80220F28[i] = 1.0f;
}

void func_0025FBE0(void)
{
    D_8020A2D4 = 0;
    func_0025FE4C();
    func_00260264();
    func_00260420();
    func_00260DA0();
    func_00263690();
    func_00261C90();
    func_00262CC0();
    func_00261E90();
    func_00262450();
    func_00263190();
}

void func_0025FC48(void)
{
    func_00262588();
    func_00261F60();
    func_00262DA4();
    func_00261D00();
    func_00263708();
    func_00260DDC();
    func_00260580();
}

void func_0025FC94(s32 code, u8 *first, u8 *second, u8 *third)
{
    func_00263400((s16)code, first, second, third);
}

void func_0025FCB4(void)
{
    func_0026372C();
    func_0025F800();
    func_002625AC();
    func_002631CC();
    func_00261F84();
    func_0025FEB4();
    func_00260270();
}

s32 func_0025FD00(s32 input)
{
    u16 value = input;
    if (value < 8) {
        return 1;
    }
    if ((u16)(value - 8) < 8) {
        return 2;
    }
    if ((u16)(value - 0x10) < 8) {
        return 3;
    }
    if ((u16)(value - 0x18) < 8) {
        return 4;
    }
    if ((u16)(value - 0x20) < 7) {
        return 5;
    }
    if ((u16)(value - 0x27) < 8) {
        return 6;
    }
    if ((u16)(value - 0x2F) < 4) {
        return 7;
    }
    return 0;
}

void func_0025FD90(s16 frame, s16 *record, s16 *output)
{
    s32 i;

    if (frame < record[0]) {
        for (i = 0; i < 4; i++) {
            output[i] = (record[i + 1] - record[i + 5]) * frame / record[0] + record[i + 5];
        }
    } else {
        for (i = 0; i < 4; i++) {
            output[i] = record[i + 1];
        }
    }
}

void func_0025FE4C(void)
{
    u16 *values = D_80220E70;

    bzero(values, sizeof(D_80220E70));
    values[0] = (u8)func_001FFBFC();
    D_80220E70[1] = (u8)func_001FFCC8();
    D_80220E70[2] = (u8)func_001FFDA4();
    D_80220E70[3] = 0;
}

static void func_0025FEB4(void)
{
    s16 result[4];
    s32 i;
    u16 *values = D_80220E70;
    s16 *record;
    s16 frame;

    if (D_80220E70[4] != 0) {
        frame = ++D_80220E70[5];
        record = (s16 *)(values + 6);
        if (frame < record[0]) {
            for (i = 0; i < 4; i++) {
                result[i] = (record[i + 1] - record[i + 5]) * frame / record[0] + record[i + 5];
            }
        } else {
            for (i = 0; i < 4; i++) {
                result[i] = record[i + 1];
            }
        }
        if (values[4] == 1) {
            values[0] = result[0];
            values[1] = result[1];
            values[2] = result[2];
            values[3] = result[3];
        } else {
            D_801CEAAC = result[0];
            D_801CEAAD = result[1];
            D_801CEAAE = result[2];
            switch (values[4]) {
            case 2:
                D_801CEAA8 = result[3];
                break;
            case 3:
                D_801CEAA9 = result[3];
                break;
            case 4:
                D_801CEAAA = result[3];
                break;
            case 5:
                D_801CEAAB = result[3];
                break;
            }
        }
        if ((s16)values[5] >= (s16)values[6]) {
            values[4] = 0;
        }
    }
}

void func_00260094(s32 mode, u16 *source)
{
    u16 *values = D_80220E70;
    u16 *record;
    s32 i = 0;

    D_80220E70[5] = 0;
    D_80220E70[4] = mode;
    record = values + 6;
    values[6] = source[0];
    /* The record has a control halfword and two groups of four values. */
    for (; i < 4; i++) {
        record[5] = source[i + 1];
        /* Keep postincrement on the second store for the observed KMC schedule. */
        (record++)[1] = source[i + 5];
    }
}

void func_002600E8(u16 mode, u16 *source)
{
    u16 *values = D_80220E70;
    u16 *record = values + 6;

    D_80220E70[11] = values[0];
    D_80220E70[12] = D_80220E70[1];
    D_80220E70[13] = D_80220E70[2];
    if (mode == 1) {
        D_80220E70[14] = D_80220E70[3];
    } else {
        switch (mode) {
        case 2:
            D_80220E70[14] = D_801CEAA8;
            break;
        case 3:
            D_80220E70[14] = D_801CEAA9;
            break;
        case 4:
            D_80220E70[14] = D_801CEAAA;
            break;
        case 5:
            D_80220E70[14] = D_801CEAAB;
            break;
        default:
            /* Retail loops at this path for selectors outside 1 through 5. */
            for (;;) {
            }
        }
    }
    record[0] = source[0];
    record[1] = source[1];
    record[2] = source[2];
    record[3] = source[3];
    record[4] = source[4];
    values[5] = 0;
    values[4] = mode;
}

void func_00260210(u16 *source)
{
    s32 i = 0;
    u16 *values = D_80220E70;
    u16 *current = values;
    u16 *record = values + 6;

    values[6] = source[0];
    for (; i < 4; i++) {
        record[5] = *current++;
        (record++)[1] = source[i + 1];
    }
    values[5] = 0;
    values[4] = 1;
}

static void func_00260264(void)
{
    D_80220E60[0] = 0;
}

static void func_00260270(void)
{
    u16 *values = D_80220E60;
    s32 mode = values[0];

    if (mode != 0) {
        D_80220E60[1]--;
        if ((s16)D_80220E60[1] < 0) {
            D_801CEAAC = 0;
            D_801CEAAD = 0;
            D_801CEAAE = 0;
            switch (mode) {
            case 1:
                D_801CEAA8 = 0;
                break;
            case 2:
                D_801CEAA9 = 0;
                break;
            case 3:
                D_801CEAAA = 0;
                break;
            case 4:
                D_801CEAAB = 0;
                break;
            }
            values[0] = 0;
        } else {
            switch (mode) {
            case 1:
                D_801CEAA8 = D_80220E60[5];
                break;
            case 2:
                D_801CEAA9 = D_80220E60[5];
                break;
            case 3:
                D_801CEAAA = D_80220E60[5];
                break;
            case 4:
                D_801CEAAB = D_80220E60[5];
                break;
            }
            D_801CEAAC = values[2];
            D_801CEAAD = values[3];
            D_801CEAAE = values[4];
        }
    }
}

void func_002603EC(s32 value, const void *values)
{
    u16 *state = D_80220E60;

    state[0] = value;
    bcopy(values, state + 1, 10);
}
