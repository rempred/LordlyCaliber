/*
 * Battle overlay utilities for status immunity, combined attacks and damage
 * variation. The same overlay also supplies projection and integer helpers.
 *
 * For a class edit, change the low bits at class ID minus one in resource
 * 0x3188AE. See battle_class_has_status_immunity for the selector mapping.
 * For combinations, battle_resolve_combined_action_code applies a kind mask,
 * then a group mask, then looks up the resulting code and target pattern.
 * Resource 0x31823A stores those three tables in a different order.
 *
 * To tune the spread of battle_roll_bounded_gaussian, see D_801D0678 (1.5).
 * The limit of 10 in battle_compute_attack_amount sets the range of variation.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/boot_euler_matrix.h"
#include "game/combat_draw.h"
#include "game/combat_types.h"
#include "game/scene_projection.h"

static const double D_801D0650;
static const double D_801D0658;
static const double D_801D0660;
static const double D_801D0668;
static const double D_801D0670;
static const double D_801D0678;

/* One byte per class. The next three pointers are views into D_801CFCC0. */
static unsigned char *g_battle_class_status_immunity_table;
static u8 *D_801D06D4;
static u8 *D_801D06D8;
static u8 *D_801D06DC;

extern unsigned char *D_801CFCC0;

void func_00020d40(float matrix[4][4], float, float, float, float, float, float, float, float, float);
void guMtxCatF(float first[4][4], float second[4][4], float output[4][4]);
extern double rand_gaussian_cached(void);
extern u32 resource_read_header_size(u32);
extern void *resource_alloc(u32);
extern void *resource_dma_read(void *, unsigned int);
extern void *resource_free(void *);

/* === Projection and vertex setup === */
/* Project point through the supplied matrix and camera into output X and Y. */
void func_00210200(float *output, float *point, float matrix[4][4],
                   float *target, float *eye, float *up, float angle)
{
    float view[4][4];
    float position[3];
    float projection_scale, depth;

    func_00020d40(view, eye[0], eye[1], eye[2], target[0], target[1], target[2],
                  up[0], up[1], up[2]);
    guMtxCatF(matrix, view, view);
    {
        float x = point[0], y = point[1], z = point[2];
        position[0] = x * view[0][0] + y * view[1][0] + z * view[2][0] + view[3][0];
        position[1] = x * view[0][1] + y * view[1][1] + z * view[2][1] + view[3][1];
        position[2] = x * view[0][2] + y * view[1][2] + z * view[2][2] + view[3][2];
    }
    /* The half-angle and its projected depth share a temporary in retail. */
    projection_scale = angle * D_801D0650 / D_801D0658;
    depth = position[2] * sinf(projection_scale);
    projection_scale = depth / func_00020bf0(projection_scale);
    output[0] = (D_801D0668 - position[0] * 320.0f / (projection_scale * D_801D0660)) / D_801D0670;
    output[1] = (240.0f - position[1] * 240.0f / projection_scale) / 2.0f;
}

/* Set vertex position, shift texture coordinates by six bits and set byte +0x0F to 255. */
void func_002103EC(CombatDrawVertex *vertex, int xInput, int yInput, int uInput, int vInput)
{
    short x = xInput;
    short y = yInput;
    short u = uInput;
    short v = vInput;
    bzero(vertex, sizeof(*vertex));
    vertex->x = x;
    vertex->y = y;
    vertex->u = (unsigned int)u << 6;
    vertex->v = (unsigned int)v << 6;
    vertex->field_0C[3] = 255;
}

/* === Integer and byte utilities === */
/* Sum start through end inclusively in descending order. Return zero if start < end. */
int battle_sum_descending_range(int start, int end) {
    int sum = 0;

    if (start >= end) {
        do {
            sum += start;
            start--;
        } while (start >= end);
    }
    return sum;
}

/*
 * Sum 1 through value for positive inputs, giving value * (value + 1) / 2.
 * Return zero for nonpositive inputs. The accumulator is a signed word.
 */
s32 battle_sum_one_to_n(s32 value) {
    s32 sum = 0;
    for (; value > 0; value--) {
        sum += value;
    }
    return sum;
}

/*
 * Copy a nonnegative byte count from src to dst, last byte first.
 * This order preserves unread bytes when shifting an overlapping range right.
 */
void battle_copy_bytes_backward(u8 *dst, u8 *src, s32 bytes)
{
  dst += bytes;
  src += bytes;
  while (0 != bytes--) {
        *--dst = *--src;
  }
}

/* Return the number of decimal digits in an unsigned word, counting zero as one digit. */
s32 battle_count_decimal_digits(u32 value) {
    if (value < 10) {
        return 1;
    }
    if (value < 100) {
        return 2;
    }
    if (value < 1000) {
        return 3;
    }
    if (value < 10000) {
        return 4;
    }
    if (value < 100000) {
        return 5;
    }
    if (value < 1000000) {
        return 6;
    }
    if (value < 10000000) {
        return 7;
    }
    if (value < 100000000) {
        return 8;
    }
    if (value < 1000000000) {
        return 9;
    }
    return 10;
}

/* === Battle variation and class immunity === */
/*
 * For a nonnegative limit, return a sample in the inclusive range from
 * negative limit to limit. Each draw uses trunc((Gaussian / 1.5) * limit).
 * Values outside the range cause another draw, so the endpoints accumulate
 * no extra weight from rejected samples.
 */
int battle_roll_bounded_gaussian(int limit)
{
    int sample = (int)((unsigned)limit + 1u);

    /* Test the integer after truncation. Even a limit of zero takes a draw. */
    while ((sample < (int)(0u - (unsigned)limit)) | (sample > limit)) {
        sample = (int)((rand_gaussian_cached() / D_801D0678) * limit);
    }
    return sample;
}

/*
 * Return 1 if either one based class ID supplies immunity to this exact
 * selector. Unrecognized selectors, including combinations, return 0.
 * Both IDs must index the loaded table. Class zero would underflow.
 *
 * Selector   Class bit   Protection bit   Effect ID
 *   0x02       0x08          0x08             3
 *   0x04       0x02          0x02             4
 *   0x08       0x04          0x04             8
 *   0x10       0x01          0x20            10
 *
 * The last two columns follow battle_effect_passes_protection_check.
 * Keep class bits 0x10 and 0x20 intact when editing immunity. The character
 * transformation rules use those bits separately.
 */
int battle_class_has_status_immunity(int first, int second, int selector)
{
    switch ((u32)selector) {
    case 2: {
        int result = 0;
        if ((g_battle_class_status_immunity_table[(u32)first - 1u] & 8) ||
            (g_battle_class_status_immunity_table[(u32)second - 1u] & 8)) {
            result = 1;
        }
        return result;
    }
    case 8: {
        int result = 0;
        if ((g_battle_class_status_immunity_table[(u32)first - 1u] & 4) ||
            (g_battle_class_status_immunity_table[(u32)second - 1u] & 4)) {
            result = 1;
        }
        return result;
    }
    case 4: {
        int result = 0;
        if ((g_battle_class_status_immunity_table[(u32)first - 1u] & 2) ||
            (g_battle_class_status_immunity_table[(u32)second - 1u] & 2)) {
            result = 1;
        }
        return result;
    }
    /* Selector 16 reads the lowest class bit, even though protection uses 0x20. */
    case 16: {
        int result = 0;
        if ((g_battle_class_status_immunity_table[(u32)first - 1u] & 1) ||
            (g_battle_class_status_immunity_table[(u32)second - 1u] & 1)) {
            result = 1;
        }
        return result;
    }
    default:
        return 0;
    }
}

/* === Combined attack lookup paths === */
/*
 * Each sibling list ends at key 0xFF. A match consumes one input byte and
 * jumps by next_offset bytes from this subtable's start. A miss advances by
 * one whole node without consuming input. The tables supply all bounds.
 */
typedef struct {
    u8 key, value;
    u16 next_offset;
} LookupNode;

/* Six bytes per node. The walker skips field_03 between the pattern and offset. */
typedef struct {
    u8 key, value, secondary, field_03;
    u16 next_offset;
} LookupPairNode;

/*
 * Walk length ordered keys in a four byte node table. Return the last
 * nonzero mask on the matched prefix, or zero if none was supplied.
 * Both walkers read input[0] before testing length on a nonempty table.
 */
static inline s32 lookup_byte(u8 *table, u8 *input, s32 length) {
    LookupNode *node = (LookupNode *)table;
    u8 *base;
    s32 result;
    u32 index = 0;
    u8 key = node->key;
    result = 0;
    if (key != 0xFF) {
        base = table;
        do {
            if (key == input[index]) {
                /* A zero value continues the path with the earlier mask still in force. */
                if (node->value != 0) {
                    result = node->value;
                }
                index++;
                node = (LookupNode *)(base + node->next_offset);
                if (index >= length) {
                    break;
                }
            } else {
                node++;
            }
            key = node->key;
        } while (key != 0xFF);
    }
    return result;
}

/*
 * Return a mask over length group keys, or zero. The caller sorts the
 * survivors of the kind test again, so bit i selects position i in group
 * order. Fewer than two selected entries end the combination attempt.
 */
s32 battle_lookup_combined_attack_group_mask(u8 *input, s32 length) {
    return lookup_byte(D_801D06D4, input, length);
}

/*
 * Read length sorted attack codes. Return the combined code and, when out
 * is nonnull, store the targeting pattern there. The defaults are 0xFF
 * (no code) and 0 (pattern). A missing deeper key leaves both values as
 * last set, even if they came from different levels.
 */
s32 battle_lookup_combined_attack_code_and_pattern(u8 *input, s32 length, u8 *out) {
    LookupPairNode *node = (LookupPairNode *)D_801D06D8;
    u8 result;
    u8 secondary = 0;
    u32 index = 0;
    u8 key = node->key;
    result = 0xFF;
    if (key != 0xFF) {
        do {
            if (key == input[index]) {
                /* Each 0xFF inherits its own field. Pattern zero is an explicit update. */
                if (node->value != 0xFF) {
                    result = node->value;
                }
                if (node->secondary != 0xFF) {
                    secondary = node->secondary;
                }
                index++;
                node = (LookupPairNode *)(D_801D06D8 + node->next_offset);
                if (index >= length) {
                    break;
                }
            } else {
                node++;
            }
            key = node->key;
        } while (key != 0xFF);
    }
    if (out != 0) {
        *out = secondary;
    }
    return result;
}

/*
 * Return a mask over length sorted kind keys, or zero. The caller first
 * keeps kinds 1, 3 and 5. Bit i selects sorted entry i for the group test.
 */
s32 battle_lookup_combined_attack_kind_mask(u8 *input, s32 length) {
    return lookup_byte(D_801D06DC, input, length);
}

/* === Table storage and lifetime === */
/*
 * Load both resources before any class or combination lookup. D_801CFCC0
 * owns the combination data. The class bytes have their own allocation.
 */
void battle_load_lookup_tables(void)
{
    unsigned char *base, *first, *second, *third;
    /* Reusing the widened offset preserves the measured load/add lifetimes. */
    u32 offset;
    D_801CFCC0 = resource_alloc(resource_read_header_size(0x31823A));
    resource_dma_read(D_801CFCC0, 0x31823A);
    base = D_801CFCC0;
    /*
     * The three u16 offsets count bytes from the resource base. Header order
     * is group mask, code and pattern, then kind mask.
     */
    offset = ((u16 *)base)[0];
    first = base + offset;
    offset = ((u16 *)base)[1];
    second = base + offset;
    offset = ((u16 *)base)[2];
    third = base + offset;
    D_801D06D4 = first;
    D_801D06D8 = second;
    D_801D06DC = third;
    g_battle_class_status_immunity_table = resource_alloc(resource_read_header_size(0x3188AE));
    resource_dma_read(g_battle_class_status_immunity_table, 0x3188AE);
}

/*
 * Release and clear both owners. D_801D06D4, D_801D06D8 and D_801D06DC
 * still point into freed storage until battle_load_lookup_tables runs again.
 */
void battle_free_lookup_tables(void)
{
    resource_free(D_801CFCC0);
    D_801CFCC0 = 0;
    resource_free(g_battle_class_status_immunity_table);
    g_battle_class_status_immunity_table = 0;
}

/* Keep the initializers after their uses so KMC loads the named doubles. */
static const double D_801D0650 = 3.141592653589793;
static const double D_801D0658 = 360.0;
static const double D_801D0660 = 1.3;
static const double D_801D0668 = 320.0;
static const double D_801D0670 = 2.0;
static const double D_801D0678 = 1.5;
