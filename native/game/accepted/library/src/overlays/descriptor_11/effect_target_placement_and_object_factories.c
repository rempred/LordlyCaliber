/*
 * Resolve actor and grid targets to world positions
 * with func_0024BF04. Build effect objects from placement
 * records, orient them along paths and select sounds by side.
 */
#include "common/bcopy.h"
#include "game/sound_channel.h"
#include "common/types.h"
#include "game/battle_record_flag.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_dispatch_e07.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p05.h"
#include "game/effect_presentation_p06.h"
#include "game/effect_presentation_p06_internal.h"

typedef struct P01Vec3 {
    float x, y, z;
} P01Vec3;

typedef s32 (*E08ScalarCallback)(u8 value);

/* Only these two word offsets are established by this consumer. */
typedef struct C3ecRecordView {
    u8 unknown_00[0x54];
    u32 value_54;
    u32 value_58;
} C3ecRecordView;

typedef struct C57cOffsetPair {
    s8 first;
    s8 second;
} C57cOffsetPair;

typedef struct P01PlacementObject P01PlacementObject;

typedef struct P01CurveState {
    u8 *context;
    u8 value_04;
    u8 unknown_05[3];
    P01Vec3 value_08;
    P01Vec3 value_14;
    P01Vec3 value_20;
    float value_2C;
    float value_30;
    float value_34;
    float *value_38;
    float *value_3C;
    float *value_40;
} P01CurveState;

typedef struct Cd84Header {
    u8 unknown_00[0xA];
    u16 flags_0A;
    s32 value_0C;
} Cd84Header;

typedef void *(*EffectFactory)(s32 argument);

typedef struct Ce74InputRecord {
    u16 value_00;
    u8 value_02;
    u8 unknown_03;
    u16 flags_04;
} Ce74InputRecord;

typedef struct {
    u16 id;
    u8 kind;
    u8 pad;
    u16 flags;
} AnimReq;

typedef struct P04Vec3 {
    float x, y, z;
} P04Vec3;

typedef struct Dc20InputRecord {
    u16 value_00;
    u8 value_02;
    u8 unknown_03;
    u16 flags_04;
} Dc20InputRecord;

typedef struct P04PresentationSpec {
    u16 value_00;
    u8 value_02;
    u8 unknown_03;
    u16 value_04;
} P04PresentationSpec;

typedef struct P04PresentationObject {
    u8 unknown_00[10];
    u16 value_0A;
    s32 value_0C;
    u8 unknown_10[12];
    P04Vec3 position;
} P04PresentationObject;

typedef void *(*P04Factory)(s32 argument, u16 value_44, u32 value_48,
                            u16 value_46, u32 value_4C);

typedef struct DfccPositionEntry {
    P01Vec3 position;
    u8 unknown_0C[0xC];
} DfccPositionEntry;

typedef struct DfccPositionPayload {
    DfccPositionEntry *entries;
} DfccPositionPayload;

typedef float DfccMatrix[4][4];

typedef struct DfccMatrixPayload {
    DfccMatrix *entries;
} DfccMatrixPayload;

typedef void *(*EffectCountFactory)(u32 value, u32 count);

/* Observed prefix and matrix view. The remaining object layout is unresolved. */
typedef struct P05ScaledObject {
    u8 unknown_00[0xA];
    u16 flags_0A;
    u8 unknown_0C[0x10];
    float matrix_1C[4][4];
} P05ScaledObject;

extern C57cOffsetPair g_func_0024C57C_offsets_9758[];
extern C57cOffsetPair g_func_0024C57C_offsets_9768[];

/* Descriptor 11 maps these double loads to ROM 0x25EDC0 and 0x25EDC8. */
extern const double D_8020A200;
extern const double D_8020A208;
/* Descriptor 11 maps these pairs to ROM 0x25EDD0 and 0x25EDE0. */
extern const double D_8020A210;
extern const double D_8020A218;
extern const double D_8020A220;
extern const double D_8020A228;

s32 func_0024BEA0(s32 position);
s32 func_0024BECC(s32 position);

/* Unqualified callback reads in the adapter bodies preserve KMC load scheduling. */
/* Each selector passes a zero-extended byte to the position callback. */
const E08ScalarCallback g_func_0024BCE8_callbacks[] = {
    (E08ScalarCallback)battle_roster_get_actor_world_x, func_0024BE1C, (E08ScalarCallback)func_0024BEA0,
};
static const E08ScalarCallback g_func_0024BF04_callbacks_08[] = {
    (E08ScalarCallback)battle_roster_get_actor_world_z, func_0024BE5C, (E08ScalarCallback)func_0024BECC,
};
static const EffectFactory g_func_0024CDD8_callbacks[] = {
    func_0026abc8, func_0026a45c, func_002697DC,
    0,
};
static const EffectFactory g_func_0024D41C_callbacks[] = { func_0026ac0c, 0, func_00269798 };
const EffectFactory D_80209734[] = { func_0026acd0, func_0026a4d0, func_00269964 };
static const EffectCountFactory g_func_0024DFCC_callbacks[] = { func_0026BDFC, func_0026B7E4, func_0026B32C };
static const P04Factory D_8020974C[] = { func_0026ad28, 0, func_00269A64 };

static void *p01_table_8020A170[] = {
    (void *)func_0025B4A0, (void *)func_0025B5F4, (void *)func_0025B714,
    (void *)func_0025B7B8, (void *)func_0025B85C, (void *)func_0025B954,
    (void *)func_0025BAD4, (void *)func_0025BBCC, (void *)func_0025BCDC,
    (void *)func_0025BE00, (void *)func_0025BEF8, (void *)func_0025C0E4,
    (void *)func_0025C1E8, (void *)func_0025C2E8, (void *)func_0025C3DC,
};

extern const P04Vec3 D_8020A230;
extern float D_80220EE0[];
extern u32 D_8020A2D4;
extern SoundChannel *D_80209770[];

extern const u16 D_801CEF10;

extern float func_001FF7EC(s16 first, s16 second);
extern s32 battle_roster_find_actor_index_at_position(u32 lane, s32 row);
extern void guMtxIdentF(float matrix[4][4]);
extern float func_0002d300(float);
extern u32 func_00022e60(void);
extern void func_001FF830(s16 first, s16 second, s16 third, s16 fourth);

static __inline__ u8 effect_index_kind(u8 index)
{
    if (index < 20) return 0;
    if ((u8)(index - 20) < 27) return 1;
    if ((u8)(index - 47) < 40) return 2;
    return 0xFF;
}

static inline s32 c57c_category_word(u8 value)
{
    s32 valid;

    if (value < 20) {
        return 0;
    }
    if ((u8)(value - 20) < 27) {
        return 1;
    }

    valid = (u8)(value - 47) < 40;
    if (valid == 0) {
        return (u16)(valid | 255);
    }
    return 2;
}

static __inline__ void p05_vector_difference(float *difference,
                                            float *point,
                                            float *position)
{
    difference[0] = point[0] - position[0];
    difference[1] = point[1] - position[1];
    difference[2] = point[2] - position[2];
}

static __inline__ float p05_vector_angle(float *vector,
                                       const double *scale,
                                       const double *divisor)
{
    float angle;
    float result;

    /* Keep the native inline square root and fallback path. */
    angle = (double)func_0002d300(vector[2] /
                __builtin_sqrtf(vector[0] * vector[0] + vector[2] * vector[2]))
                * *scale / *divisor;
    if (vector[0] < 0.0f) {
        result = 360.0f - angle;
    } else {
        result = angle;
    }
    return result;
}

static inline void func_0024CD84_inline(struct Cd84Header *object, u32 flags) {
    u16 f = flags;
    s16 v;
    object->flags_0A |= f & 0xD000;
    if (f & 0x1000) {
        if (f & 0x400) {
            v = (f & 0x800) ? 10000 : -10000;
        } else {
            v = (f & 0x800) ? 1000 : -1000;
        }
        object->value_0C = v;
    }
}

static __inline__ void p05_orientation(P05Vec3 *vector, u8 attributes,
                                      P05Vec3 *position)
{
    P04Vec3 basis;

    basis = D_8020A230;
    if (attributes & 0x40) {
        func_0025F058(D_80220EE0, position);
    } else {
        if (attributes & 0x80) {
            basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
        }
        func_0026C230(&basis, position);
    }
}

s32 func_0024BEA0(s32 position)
{
    return (position - 47) / 4 * 38 - 171;
}

s32 func_0024BECC(s32 position)
{
    return (position - 47) % 4 * 38 - 57;
}

void func_0024BF04(u8 value, P01Vec3 *output, s32 flags)
{
    s32 rawIndex;
    s32 index;
    float third;
    /* Preserve KMC's entry-copy order with the consumed byte flag view. */
    u8 flagBits = (u8)flags;

    if (value < 20) {
        rawIndex = 0;
    } else {
        rawIndex = 1;
        if ((u8)(value - 20) >= 27) {
            /* Preserve the range branch through KMC's early selector pass. */
            s32 valid = (u8)(value - 47) < 40;

            if (valid == 0) {
                rawIndex = (u16)(valid | 255);
            } else {
                rawIndex = 2;
            }
        }
    }

    /* The classifier yields 0, 1, 2 or 255. These shifts preserve its value
     * while retaining a separate selector view through early KMC lowering. */
    index = (rawIndex << 8) >> 8;

    output->x = (float)g_func_0024BCE8_callbacks[index](value);
    third = (float)((E08ScalarCallback *)g_func_0024BF04_callbacks_08)[index](value);
    output->z = third;

    if (index == 0) {
        output->y = (float)battle_roster_get_actor_world_y(value);
        if (flagBits & 0x20) {
            output->y += (float)battle_actor_get_pose_y_offset(battle_roster_lookup_actor(value));
        } else if (flagBits & 0x10) {
            output->y += (float)(battle_actor_get_pose_y_offset(battle_roster_lookup_actor(value)) / 2);
        }
    } else {
        float second = func_001FF7EC((s16)(s32)output->x, (s16)(s32)third);

        output->y = second;
        if (flagBits & 0x20) {
            output->y = second + 38.0f;
        } else if (flagBits & 0x10) {
            output->y = second + 19.0f;
        }
    }
}

void func_0024C0DC(u8 value, P01Vec3 *output,
                   float xOffset, float yOffset, float zOffset)
{
    s32 index;
    float third;

    if (value < 20) {
        index = 0;
    } else {
        index = 1;
        if ((u8)(value - 20) >= 27) {
            /* Keep the flag and halfword fallback through KMC's selector pass. */
            s32 valid = (u8)(value - 47) < 40;

            if (valid == 0) {
                index = (u16)(valid | 255);
            } else {
                index = 2;
            }
        }
    }

    output->x = (float)g_func_0024BCE8_callbacks[index](value) + xOffset;
    third = (float)((E08ScalarCallback *)g_func_0024BF04_callbacks_08)[index](value) + zOffset;
    output->z = third;
    output->y = func_001FF7EC((s16)(s32)output->x, (s16)(s32)third) + yOffset;
}

void func_0024C204(u8 *values, P01Vec3 *output, s32 flags)
{
    P01Vec3 sum;
    P01Vec3 current;
    s16 count;
    /* Keep the consumed byte flag view while retaining the word interface. */
    u8 flagBits = (u8)flags;

    bzero(&sum, sizeof(sum));
    for (count = 0; values[count] != 255; count++) {
        func_0024BF04(values[count], &current, flagBits);
        sum.y += current.y;
        sum.z += current.z;
    }

    /* Retail copies the last temporary x. Only y and z are accumulated. */
    output->x = current.x;
    output->y = sum.y / (float)count;
    output->z = sum.z / (float)count;
}

s16 func_0024C2F8(P01Vec3 *position)
{
    float first = position->z / 38.0f;
    float second = position->x / 38.0f;
    s16 result;

    first += 1.0f;
    second += 4.0f;
    result = battle_roster_find_actor_index_at_position((s32)first, (s32)second);
    if (result != -1) {
        if (battle_actor_is_absent_or_has_flag_0(battle_roster_lookup_actor(result)) != 0) {
            result = -1;
        }
    }
    return result;
}

s16 func_0024C3A0(u8 c) {
    s32 v = c - 20;
    return battle_roster_find_actor_index_at_position(v % 3, v / 3);
}

s16 func_0024C3EC(u8 value)
{
    C3ecRecordView *record = battle_roster_lookup_actor(value);

    return (s16)(record->value_58 * 3U + record->value_54 + 20U);
}

void func_0024C428(u8 *output, u8 index)
{
    s16 i;
    s16 count;
    u8 kind = effect_index_kind(index);
    s32 found = g_func_0024BCE8_callbacks[kind](index) >= 0;
    s32 base = found * 18 + 20;

    for (i = 0, count = 0; i < 9; i++) {
        u8 position = i + base;

        if (battle_roster_find_actor_index_at_position((position - 20) % 3, (position - 20) / 3) == -1) {
            output[count++] = position;
        }
    }
    output[count] = 0xFF;
}

void func_0024C57C(u8 value, P01Vec3 *output, s32 mode)
{
    s32 callbackIndex;
    s32 loopIndex;
    E08ScalarCallback firstCallback;
    float first;
    float second;
    s16 i;
    /* Preserve the word interface and name its consumed byte view. */
    u8 modeBits = (u8)mode;

    /* The category values 0, 1, 2 and 255 survive both signed views.
     * Keep the two-step forms through early KMC lowering so dispatch and
     * the loop can retain distinct value lifetimes. */
    callbackIndex = (c57c_category_word(value) << 8) >> 8;
    firstCallback = g_func_0024BCE8_callbacks[callbackIndex];
    loopIndex = (callbackIndex << 8) >> 8;

    first = (float)firstCallback(value);
    second = (float)g_func_0024BF04_callbacks_08[callbackIndex](value);
    for (i = 0; i < 4; i++) {
        float firstOffset;
        float secondOffset;

        if (loopIndex == 2) {
            firstOffset = (float)(g_func_0024C57C_offsets_9768[i].first * 19);
            secondOffset = (float)(g_func_0024C57C_offsets_9768[i].second * 19);
        } else {
            firstOffset = (float)(g_func_0024C57C_offsets_9758[i + modeBits * 4].first * 38);
            secondOffset = (float)(g_func_0024C57C_offsets_9758[i + modeBits * 4].second * 38);
        }

        output[i].x = first + firstOffset;
        output[i].z = second + secondOffset;
        output[i].y = func_001FF7EC((s16)(s32)output[i].x,
                                  (s16)(s32)output[i].z);
    }
}

void func_0024C7A4(void *output, void *first, void *second)
{
    ((P06Vec3 *)output)->x = ((P06Vec3 *)first)->x - ((P06Vec3 *)second)->x;
    ((P06Vec3 *)output)->y = ((P06Vec3 *)first)->y - ((P06Vec3 *)second)->y;
    ((P06Vec3 *)output)->z = ((P06Vec3 *)first)->z - ((P06Vec3 *)second)->z;
}

void func_0024C7D8(P01Vec3 *input, P01PlacementObject *object)
{
    /* The three vector blocks are copied as one sequence below. */
    float rows[9];
    float (*matrix)[4] = (float (*)[4])object;
    s32 row;
    s32 column;
    s32 index;

    rows[3] = 0.0f;
    rows[4] = 1.0f;
    rows[5] = 0.0f;
    rows[6] = input->x;
    rows[7] = input->y;
    rows[8] = input->z;

    func_0025EEF8(&rows[3], &rows[6], &rows[0]);
    func_0025EEF8(&rows[6], &rows[0], &rows[3]);
    guMtxIdentF(matrix);

    for (row = 0, index = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) {
            matrix[row][column] = rows[index++];
        }
    }
}

float func_0024C8B4(float *vector)
{
    float angle;
    float result;

    /* Preserve KMC's inline square root and its fallback call. */
    angle = (double)func_0002d300(vector[2] /
                __builtin_sqrtf(vector[0] * vector[0] + vector[2] * vector[2]))
                * D_8020A200 / D_8020A208;
    if (vector[0] < 0.0f) {
        result = 360.0f - angle;
    } else {
        result = angle;
    }
    return result;
}

s32 func_0024C964(float *position, u8 index, float heading)
{
    float difference[3];
    float point[3];
    float side;
    float first_angle;
    float second_angle;

    func_0024BF04(index, (struct P01Vec3 *)point, 0);
    side = (0.0f < position[0]) ? 1.0f : -1.0f;
    point[2] -= side * 10.0f;
    p05_vector_difference(difference, point, position);
    first_angle = p05_vector_angle(difference, &D_8020A210, &D_8020A218);

    point[2] += side * 20.0f;
    p05_vector_difference(difference, point, position);
    second_angle = p05_vector_angle(difference, &D_8020A220, &D_8020A228);

    if ((first_angle <= heading) & (heading <= second_angle)) {
        return 1;
    }
    if (second_angle < heading) {
        return 2;
    }
    return 0;
}

void func_0024CBC8(void *stateMemory, s16 count, float scale, s32 flags)
{
    P01CurveState *state = stateMemory;
    P01Vec3 *direction = &state->value_20;
    s32 bytes;

    state->value_20.x = state->value_14.x - state->value_08.x;
    state->value_20.y = state->value_14.y - state->value_08.y;
    state->value_20.z = state->value_14.z - state->value_08.z;
    state->value_2C = func_0025EF78(direction);
    func_0025EFC8(direction);
    bytes = (s16)count * 4;
    state->value_38 = resource_alloc(bytes);
    state->value_3C = resource_alloc(bytes);
    state->value_40 = resource_alloc(bytes);
    state->value_30 = 0.0f;
    state->value_38[0] = 0.0f;
    state->value_38[1] = state->value_2C / 3.0f;
    state->value_38[2] = (state->value_2C + state->value_2C) / 3.0f;
    state->value_38[3] = state->value_2C;
    state->value_3C[0] = 0.0f;
    state->value_3C[1] = state->value_2C * scale * 0.25f;
    state->value_3C[2] = state->value_3C[1];
    if (flags & 0x10) {
        state->value_3C[3] = 20.0f;
    } else {
        state->value_3C[3] = 0.0f;
    }
    func_0026C9CC((s16)count, state->value_38, state->value_3C, state->value_40);
}

void func_0024CD40(void *stateView)
{
    P01CurveState *fields = (P01CurveState *)stateView;

    resource_free((u8 *)fields->value_38);
    fields->value_38 = 0;
    resource_free((u8 *)fields->value_3C);
    fields->value_3C = 0;
    resource_free((u8 *)fields->value_40);
    fields->value_40 = 0;
}

void func_0024CD84(Cd84Header *object, u32 flags)
{
    object->flags_0A |= flags & 0xD000;
    if (flags & 0x1000) {
        s16 selected;

        if (flags & 0x400) {
            selected = (flags & 0x800) ? 10000 : -10000;
        } else {
            selected = (flags & 0x800) ? 1000 : -1000;
        }
        object->value_0C = selected;
    }
}

void *func_0024CDD8(void *recordView)
{
    Ce74InputRecord *record = (Ce74InputRecord *)recordView;
    Cd84Header *object;
    u16 flags;

    object = g_func_0024CDD8_callbacks[record->value_02 & 3](record->value_00);
    flags = record->flags_04;
    object->flags_0A |= flags & 0xD000;
    if (flags & 0x1000) {
        /* The word store receives a signed-halfword intermediate. */
        s16 selected;

        if (flags & 0x400) {
            selected = (flags & 0x800) ? 10000 : -10000;
        } else {
            selected = (flags & 0x800) ? 1000 : -1000;
        }
        object->value_0C = selected;
    }
    return (u8 *)object + 0x1C;
}

void *func_0024CE74(Ce74InputRecord *record)
{
    Cd84Header *object;
    u16 flags;

    object = g_func_0024D41C_callbacks[record->value_02 & 3](record->value_00);
    flags = record->flags_04;
    object->flags_0A |= flags & 0xD000;
    if (flags & 0x1000) {
        /* The word store receives a signed-halfword intermediate. */
        s16 selected;

        if (flags & 0x400) {
            selected = (flags & 0x800) ? 10000 : -10000;
        } else {
            selected = (flags & 0x800) ? 1000 : -1000;
        }
        object->value_0C = selected;
    }
    return (u8 *)object + 0x1C;
}

/* Descriptor 11 maps this dispatch subtable to original ROM 0x25E2F4. */
struct P01PlacementObject *func_0024CF10(P05FactoryRecord *record)
{
    Cd84Header *node = D_80209734[record->selector_02 & 3](record->value_00);
    u16 flags = record->flags_04;

    node->flags_0A |= flags & 0xD000;
    if (flags & 0x1000) {
        s16 value;

        if (flags & 0x400) {
            value = flags & 0x800 ? 10000 : -10000;
        } else {
            value = flags & 0x800 ? 1000 : -1000;
        }
        node->value_0C = value;
    }
    return (struct P01PlacementObject *)((u8 *)node + 0x1C);
}

struct P01PlacementObject *func_0024CFAC(void *argument, s32 index)
{
    P05FactoryRecord *record = argument;
    Cd84Header *node = func_002698A0(record->value_00, p01_table_8020A170[index]);
    u16 flags = record->flags_04;

    node->flags_0A |= flags & 0xD000;
    if (flags & 0x1000) {
        s16 value;

        if (flags & 0x400) {
            value = flags & 0x800 ? 10000 : -10000;
        } else {
            value = flags & 0x800 ? 1000 : -1000;
        }
        node->value_0C = value;
    }
    return (struct P01PlacementObject *)((u8 *)node + 0x1C);
}

u8 *func_0024D03C(AnimReq *r, u8 x) {
    u8 *o = g_func_0024DFCC_callbacks[r->kind & 3](r->id, x);
    func_0024CD84_inline((struct Cd84Header *)o, r->flags);
    return o + 0x1C;
}

u8 *func_0024D0D8(AnimReq *r, s32 x) {
    u8 *o = ((P04Factory *)D_8020974C)[r->kind & 3](r->id, 8, x, 8, x);
    func_0024CD84_inline((struct Cd84Header *)o, r->flags);
    return o + 0x1C;
}

void *func_0024D180(void *vectorView, void *recordView)
{
    P04Vec3 *vector = (P04Vec3 *)vectorView;
    Ce74InputRecord *record = (Ce74InputRecord *)recordView;
    s32 mode = record->value_02 & 3;
    P04Vec3 basis;

    switch (mode) {
    case 0: {
        P04PresentationObject *object;
        u16 flags;
        s16 selected;

        object = g_func_0024CDD8_callbacks[mode](record->value_00);
        flags = record->flags_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        object->position.x = vector->x;
        object->position.y = vector->y;
        object->position.z = vector->z;
        return object;
    }
    case 1: {
        P04PresentationObject *object;
        u16 flags;
        s16 selected;
        u8 attributes;
        P04Vec3 *payload;

        object = g_func_0024CDD8_callbacks[mode](record->value_00);
        flags = record->flags_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        attributes = record->value_02;
        basis = D_8020A230;
        payload = &object->position;
        if (attributes & 0x40) {
            func_0025F058(D_80220EE0, payload);
        } else {
            if (attributes & 0x80) {
                basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
            }
            func_0026C230(&basis, payload);
        }
        func_0025F150(payload, vector);
        return (u8 *)payload - 0x1C;
    }
    case 2: {
        P04PresentationObject *object;
        u16 flags;
        s16 selected;
        u8 attributes;
        P04Vec3 *payload;

        object = g_func_0024CDD8_callbacks[mode](record->value_00);
        flags = record->flags_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        attributes = record->value_02;
        basis = D_8020A230;
        payload = &object->position;
        if (attributes & 0x40) {
            func_0025F058(D_80220EE0, payload);
        } else {
            if (attributes & 0x80) {
                basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
            }
            func_0026C230(&basis, payload);
        }
        func_0025F150(payload, vector);
        return (u8 *)payload - 0x1C;
    }
    }
    return 0;
}

void *func_0024D41C(void *vectorView, void *recordView)
{
    P04Vec3 *vector = (P04Vec3 *)vectorView;
    Ce74InputRecord *record = (Ce74InputRecord *)recordView;
    s32 mode = record->value_02 & 3;
    P04Vec3 basis;

    switch (mode) {
    case 0: {
        P04PresentationObject *object;
        u16 flags;
        s16 selected;

        object = g_func_0024D41C_callbacks[mode](record->value_00);
        flags = record->flags_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        object->position.x = vector->x;
        object->position.y = vector->y;
        object->position.z = vector->z;
        return object;
    }
    case 1: {
        P04PresentationObject *object;
        u16 flags;
        s16 selected;
        u8 attributes;
        P04Vec3 *payload;

        object = g_func_0024D41C_callbacks[mode](record->value_00);
        flags = record->flags_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        attributes = record->value_02;
        basis = D_8020A230;
        payload = &object->position;
        if (attributes & 0x40) {
            func_0025F058(D_80220EE0, payload);
        } else {
            if (attributes & 0x80) {
                basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
            }
            func_0026C230(&basis, payload);
        }
        func_0025F150(payload, vector);
        return (u8 *)payload - 0x1C;
    }
    case 2: {
        P04PresentationObject *object;
        u16 flags;
        s16 selected;
        u8 attributes;
        P04Vec3 *payload;

        object = g_func_0024D41C_callbacks[mode](record->value_00);
        flags = record->flags_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        attributes = record->value_02;
        basis = D_8020A230;
        payload = &object->position;
        if (attributes & 0x40) {
            func_0025F058(D_80220EE0, payload);
        } else {
            if (attributes & 0x80) {
                basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
            }
            func_0026C230(&basis, payload);
        }
        func_0025F150(payload, vector);
        return (u8 *)payload - 0x1C;
    }
    }
    return 0;
}

P05BuilderObject *func_0024D6B8(P05Vec3 *vector, P05BuilderSpec *spec, float scale)
{
    s32 mode = spec->attributes_02 & 3;

    switch ((u8)mode) {
    case 0: {
        P05BuilderObject *object;
        u16 flags;
        s16 value;

        object = g_func_0024CDD8_callbacks[0](spec->value_00);
        flags = spec->flags_04;
        object->flags_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                if (flags & 0x800) value = 10000;
                else value = -10000;
            } else {
                if (flags & 0x800) value = 1000;
                else value = -1000;
            }
            object->value_0C = value;
        }
        object->position.x = vector->x;
        object->position.y = vector->y;
        object->position.z = vector->z;
        object->scale.x = object->scale.y = object->scale.z = scale;
        return object;
    }
    case 1: {
        P05BuilderObject *object;
        u16 flags;
        s16 value;
        u8 attributes;
        P05Vec3 scaling;
        P05Vec3 *position;

        object = g_func_0024CDD8_callbacks[1](spec->value_00);
        flags = spec->flags_04;
        object->flags_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                if (flags & 0x800) value = 10000;
                else value = -10000;
            } else {
                if (flags & 0x800) value = 1000;
                else value = -1000;
            }
            object->value_0C = value;
        }
        attributes = spec->attributes_02;
        position = &object->position;
        p05_orientation(vector, attributes, position);
        func_0025F150(position, vector);
        scaling.x = scaling.y = scaling.z = scale;
        func_0025F080(&scaling, position, position);
        return (P05BuilderObject *)((u8 *)position - 0x1C);
    }
    case 2: {
        P05BuilderObject *object;
        u16 flags;
        s16 value;
        u8 attributes;
        P05Vec3 scaling;
        P05Vec3 *position;

        object = g_func_0024CDD8_callbacks[2](spec->value_00);
        flags = spec->flags_04;
        object->flags_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                if (flags & 0x800) value = 10000;
                else value = -10000;
            } else {
                if (flags & 0x800) value = 1000;
                else value = -1000;
            }
            object->value_0C = value;
        }
        attributes = spec->attributes_02;
        position = &object->position;
        p05_orientation(vector, attributes, position);
        func_0025F150(position, vector);
        scaling.x = scaling.y = scaling.z = scale;
        func_0025F080(&scaling, position, position);
        return (P05BuilderObject *)((u8 *)position - 0x1C);
    }
    }
    return 0;
}

void *func_0024DA10(u32 value, void *argument)
{
    P01Vec3 position;

    func_0024BF04((u8)value, &position, ((u8 *)argument)[2] & 0xF0);
    return func_0024D180(&position, argument);
}

void func_0024DA50(u8 value, void *argument)
{
    P01Vec3 position;

    func_0024BF04(value, &position, ((u8 *)argument)[2] & 0xF0);
    func_0024D41C(&position, argument);
}

P05BuilderObject *func_0024DA90(u8 index, P05BuilderSpec *spec, float scale)
{
    P05Vec3 vector;

    func_0024BF04(index, (struct P01Vec3 *)&vector, spec->attributes_02 & 0xF0);
    return func_0024D6B8(&vector, spec, scale);
}

void *func_0024DAE4(void *vectorView, void *recordView, s32 index)
{
    P04Vec3 *vector = (P04Vec3 *)vectorView;
    Ce74InputRecord *record = (Ce74InputRecord *)recordView;
    P04PresentationObject *object;
    u16 flags;
    s16 selected;
    u8 attributes;
    P04Vec3 basis;
    P04Vec3 *payload;

    object = (P04PresentationObject *)func_002698A0(record->value_00, p01_table_8020A170[index]);
    flags = record->flags_04;
    object->value_0A |= flags & 0xD000;
    if (flags & 0x1000) {
        if (flags & 0x400) {
            selected = (flags & 0x800) ? 10000 : -10000;
        } else {
            selected = (flags & 0x800) ? 1000 : -1000;
        }
        object->value_0C = selected;
    }
    attributes = record->value_02;
    basis = D_8020A230;
    payload = &object->position;
    if (attributes & 0x40) {
        func_0025F058(D_80220EE0, payload);
    } else {
        if (attributes & 0x80) {
            basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
        }
        func_0026C230(&basis, payload);
    }
    func_0025F150(payload, vector);
    return (u8 *)payload - 0x1C;
}

void *func_0024DC20(u8 value, Dc20InputRecord *record, s32 index)
{
    P01Vec3 position;
    P04Vec3 basis;
    P04PresentationObject *object;
    P01Vec3 *vector;
    u16 flags;
    s16 selected;
    u8 attributes;
    P04Vec3 *payload;

    func_0024BF04(value, &position, record->value_02 & 0xF0);
    object = (P04PresentationObject *)func_002698A0(record->value_00, p01_table_8020A170[index]);
    flags = record->flags_04;
    object->value_0A |= flags & 0xD000;
    vector = &position;
    if (flags & 0x1000) {
        if (flags & 0x400) {
            selected = (flags & 0x800) ? 10000 : -10000;
        } else {
            selected = (flags & 0x800) ? 1000 : -1000;
        }
        object->value_0C = selected;
    }
    attributes = record->value_02;
    basis = D_8020A230;
    payload = &object->position;
    if (attributes & 0x40) {
        func_0025F058(D_80220EE0, payload);
    } else {
        if (attributes & 0x80) {
            basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
        }
        func_0026C230(&basis, payload);
    }
    func_0025F150(payload, vector);
    return (u8 *)payload - 0x1C;
}

P04PresentationObject *func_0024DD7C(P04Vec3 *vector, P04PresentationSpec *spec, void *argument)
{
    s32 mode = spec->value_02 & 3;
    switch ((u8)mode) {
    case 0: {
        P04PresentationObject *object;
        u16 flags;
        s16 value;
        object = ((P04Factory *)D_8020974C)[mode](spec->value_00, 8, (u32)argument, 8, (u32)argument);
        flags = spec->value_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                if (flags & 0x800) value = 10000;
                else value = -10000;
            } else {
                if (flags & 0x800) value = 1000;
                else value = -1000;
            }
            object->value_0C = value;
        }
        object->position.x = vector->x;
        object->position.y = vector->y;
        object->position.z = vector->z;
        return object;
    }
    case 2: {
        P04PresentationObject *object;
        u16 flags;
        s16 value;
        u8 attributes;
        P04Vec3 basis;
        P04Vec3 *position;
        object = ((P04Factory *)D_8020974C)[mode](spec->value_00, 8, (u32)argument, 8, (u32)argument);
        flags = spec->value_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                if (flags & 0x800) value = 10000;
                else value = -10000;
            } else {
                if (flags & 0x800) value = 1000;
                else value = -1000;
            }
            object->value_0C = value;
        }
        attributes = spec->value_02;
        basis = D_8020A230;
        position = &object->position;
        if (attributes & 0x40) {
            func_0025F058(D_80220EE0, position);
        } else {
            if (attributes & 0x80) {
                basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
            }
            func_0026C230(&basis, position);
        }
        func_0025F150(position, vector);
        return (P04PresentationObject *)((u8 *)position - 0x1C);
    }
    }
    return 0;
}

P04PresentationObject *func_0024DF7C(u8 index, P04PresentationSpec *spec, void *argument)
{
    P04Vec3 vector;

    func_0024BF04(index, (struct P01Vec3 *)&vector, spec->value_02 & 0xF0);
    return func_0024DD7C(&vector, spec, argument);
}

void *func_0024DFCC(P01Vec3 *vectors, void *recordView, s32 count)
{
    Ce74InputRecord *record = (Ce74InputRecord *)recordView;
    s32 mode = record->value_02 & 3;
    P04Vec3 basis;
    s16 i;

    switch (mode) {
    case 0: {
        Cd84Header *object;
        DfccPositionPayload *payload;
        u16 flags;
        s16 selected;

        object = g_func_0024DFCC_callbacks[mode](record->value_00, (u8)count);
        flags = record->flags_04;
        object->flags_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        payload = (DfccPositionPayload *)((u8 *)object + 0x1C);
        for (i = 0; i < (u8)count; i++) {
            payload->entries[i].position.x = vectors[i].x;
            payload->entries[i].position.y = vectors[i].y;
            payload->entries[i].position.z = vectors[i].z;
        }
        return (u8 *)payload - 0x1C;
    }
    case 1: {
        Cd84Header *object;
        DfccMatrixPayload *payload;
        u16 flags;
        s16 selected;

        object = g_func_0024DFCC_callbacks[mode](record->value_00, (u8)count);
        flags = record->flags_04;
        object->flags_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        payload = (DfccMatrixPayload *)((u8 *)object + 0x1C);
        for (i = 0; i < (u8)count; i++) {
            u8 attributes;
            P01Vec3 *vector;
            DfccMatrix *matrix;
            DfccMatrix *entries;

            attributes = record->value_02;
            entries = payload->entries;
            basis = D_8020A230;
            /* Keep retail offset-first sums. Pointer indexing reverses them. */
            vector = (P01Vec3 *)((u32)(i * sizeof(*vectors)) + (u32)vectors);
            matrix = (DfccMatrix *)((u32)(i * sizeof(*entries)) + (u32)entries);
            if (attributes & 0x40) {
                func_0025F058(D_80220EE0, matrix);
            } else {
                if (attributes & 0x80) {
                    basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
                }
                func_0026C230(&basis, matrix);
            }
            func_0025F150(matrix, vector);
        }
        return (u8 *)payload - 0x1C;
    }
    case 2: {
        Cd84Header *object;
        DfccMatrixPayload *payload;
        u16 flags;
        s16 selected;

        object = g_func_0024DFCC_callbacks[mode](record->value_00, (u8)count);
        flags = record->flags_04;
        object->flags_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        payload = (DfccMatrixPayload *)((u8 *)object + 0x1C);
        for (i = 0; i < (u8)count; i++) {
            u8 attributes;
            P01Vec3 *vector;
            DfccMatrix *matrix;
            DfccMatrix *entries;

            attributes = record->value_02;
            entries = payload->entries;
            basis = D_8020A230;
            /* Keep retail offset-first sums. Pointer indexing reverses them. */
            vector = (P01Vec3 *)((u32)(i * sizeof(*vectors)) + (u32)vectors);
            matrix = (DfccMatrix *)((u32)(i * sizeof(*entries)) + (u32)entries);
            if (attributes & 0x40) {
                func_0025F058(D_80220EE0, matrix);
            } else {
                if (attributes & 0x80) {
                    basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
                }
                func_0026C230(&basis, matrix);
            }
            func_0025F150(matrix, vector);
        }
        return (u8 *)payload - 0x1C;
    }
    }
    return 0;
}

void func_0024E408(u16 value)
{
    Cd84Header *object = func_0026C070(value);

    object->flags_0A |= 0x8000;
}

P05ScaledObject *func_0024E430(u16 value, float scale)
{
    P05Vec3 scaling;
    P05ScaledObject *object = func_0026C070(value);

    object->flags_0A |= 0x8000;
    scaling.x = scaling.y = scaling.z = scale;
    func_0025F080(&scaling, object->matrix_1C, object->matrix_1C);
    return object;
}

void func_0024E490(u32 value, const u8 *records, u32 count)
{
    P01Vec3 position;
    /* Keep the consumed byte count while retaining the word interface. */
    u8 countBits = (u8)count;
    s16 index;

    /* KMC marks const-pointer loads invariant. Use an unqualified byte view
       to retain the load's dependencies on generated stack saves. */
    func_0024BF04((u8)value, &position, ((u8 *)records)[2] & 0xF0);
    for (index = 0; index < countBits; index++) {
        const u8 *record = records;

        records += 6;
        func_0024D180(&position, (void *)record);
    }
}

void *func_0024E510(void *vectorView, void *recordView)
{
    P04Vec3 *vector = (P04Vec3 *)vectorView;
    Ce74InputRecord *record = (Ce74InputRecord *)recordView;
    s32 mode = record->value_02 & 3;
    P04Vec3 basis;

    switch (mode) {
    case 0: {
        P04PresentationObject *object;
        u16 flags;
        s16 selected;

        object = (P04PresentationObject *)D_80209734[mode](record->value_00);
        flags = record->flags_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        object->position.x = vector->x;
        object->position.y = vector->y;
        object->position.z = vector->z;
        return object;
    }
    case 1: {
        P04PresentationObject *object;
        u16 flags;
        s16 selected;
        u8 attributes;
        P04Vec3 *payload;

        object = (P04PresentationObject *)D_80209734[mode](record->value_00);
        flags = record->flags_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        attributes = record->value_02;
        basis = D_8020A230;
        payload = &object->position;
        if (attributes & 0x40) {
            func_0025F058(D_80220EE0, payload);
        } else {
            if (attributes & 0x80) {
                basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
            }
            func_0026C230(&basis, payload);
        }
        func_0025F150(payload, vector);
        return (u8 *)payload - 0x1C;
    }
    case 2: {
        P04PresentationObject *object;
        u16 flags;
        s16 selected;
        u8 attributes;
        P04Vec3 *payload;

        object = (P04PresentationObject *)D_80209734[mode](record->value_00);
        flags = record->flags_04;
        object->value_0A |= flags & 0xD000;
        if (flags & 0x1000) {
            if (flags & 0x400) {
                selected = (flags & 0x800) ? 10000 : -10000;
            } else {
                selected = (flags & 0x800) ? 1000 : -1000;
            }
            object->value_0C = selected;
        }
        attributes = record->value_02;
        basis = D_8020A230;
        payload = &object->position;
        if (attributes & 0x40) {
            func_0025F058(D_80220EE0, payload);
        } else {
            if (attributes & 0x80) {
                basis.x = -vector->x < 0.0f ? -1.0f : 1.0f;
            }
            func_0026C230(&basis, payload);
        }
        func_0025F150(payload, vector);
        return (u8 *)payload - 0x1C;
    }
    }
    return 0;
}

void func_0024E7AC(u8 value, u32 flags)
{
    s16 first = 0;
    s16 second = 0;

    if (value != 0xFF) {
        s16 parity = ((s32)func_00022e60() % 50) % 2;
        s16 opposite = parity ^ 1;

        /* Define the first result after the call, using the other zero value. */
        first = second;

        if (flags & 1) {
            first = value;
        }
        if (flags & 2) {
            second = value;
        }
        if (parity) {
            first = -first;
        }
        if (opposite) {
            second = -second;
        }
    }
    func_001FF830(first, second, 0, 0);
}

void func_0024E898(u8 value, s32 argument)
{
    P01Vec3 position;

    func_0024BF04(value, &position, 0x20);
    func_0026CCB4(position.x, position.y, position.z, argument);
}

void func_0024E8DC(u8 index, s32 value)
{
    s16 found = g_func_0024BCE8_callbacks[effect_index_kind(index)](index) >= 0;

    value = value * 2 + found;
    func_00208DC8(D_80209770[D_8020A2D4], ((const u16 *)(u32)&D_801CEF10)[value]);
    if (++D_8020A2D4 >= 2) {
        D_8020A2D4 = 0;
    }
}

void func_0024E9BC(s32 argument, u8 index, s32 value)
{
    s16 found = g_func_0024BCE8_callbacks[effect_index_kind(index)](index) >= 0;

    value = value * 2 + found;
    func_00208DC8((void *)argument, ((const u16 *)(u32)&D_801CEF10)[value]);
}
