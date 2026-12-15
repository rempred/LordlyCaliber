/*
 * Sample E06CurveKey tracks for scale, rotation, translation
 * and alpha. Combine node transforms in hierarchy
 * order and update draw positions and render sort keys.
 */
#include "game/effect_model_e06_internal.h"

static const double D_80220B90;
static const double D_80220B98;

void func_00267750(s32 count, E06FlagNode **nodes)
{
    s32 i;
    for (i = 0; i < count; i++, nodes++) {
        if (*nodes != 0) {
            (*nodes)->unk0C = 1;
        }
    }
}

void func_00267788(s32 count, E06FloatNode **nodes, s32 increment)
{
    s32 i;
    for (i = 0; i < count; i++, nodes++) {
        if (*nodes != 0) {
            (*nodes)->unk08 += (float)increment;
        }
    }
}

void func_002677D0(s32 count, E06TripleNode **nodes, s32 increment)
{
    s32 i;
    E06TripleNode *node;
    for (i = 0; i < count; i++, nodes++) {
        node = *nodes;
        if (node != 0) {
            node->unk04 += increment;
            node->unk08 += increment;
            node->unk0C += increment;
        }
    }
}

void func_00267828(E06ResourcePair *pairs)
{
    s32 i;
    for (i = 0; pairs[i].unk00 != -1 || pairs[i].unk02 != 0; i++) {
        func_00261560(pairs[i].unk02);
    }
}

void func_002678A4(E06ResourcePair *pairs)
{
    s32 i;
    for (i = 0; pairs[i].unk00 != -1 || pairs[i].unk02 != 0; i++) {
        func_00260CE0(8, pairs[i].unk02, 0);
    }
}

s32 func_00267928(s32 value, E06ResourcePair *pairs)
{
    s32 i = 0;
    for (;;) {
        if (pairs[i].unk00 == -1 && pairs[i].unk02 == 0) {
            i--;
            if (i < 0) i = 0;
            break;
        }
        if (value == pairs[i].unk00) break;
        if (value < pairs[i].unk00) {
            i--;
            if (i < 0) i = 0;
            break;
        }
        i++;
    }
    return pairs[i].unk02;
}

float func_00267990(Func00269F00Curve *curve, float value)
{
    E06CurveKey *keys;
    E06CurveKey *first;
    E06CurveKey *second;
    float width;
    float slope;
    float range;
    float first_time;
    float second_time;
    float first_value;
    float second_value;
    float first_slope;
    float second_slope;
    float delta2;
    float delta3;
    float inverse;
    float inverse2;
    float cubic;
    float twice;
    float triple;
    float quadratic;
    float part;
    s32 low;
    s32 high;
    s32 mid;

    if (curve == 0 || curve->count == 0) return 0.0f;
    keys = curve->keys;
    if (value < keys[0].time) {
        switch (curve->before) {
        case 0:
            return keys[0].value;
        case 1:
            if (curve->count == 1) return keys[0].value;
            first = keys;
            width = first[1].time - first[0].time;
            if (curve->mode == 1 && width != 0.0) {
                slope = (first[1].value - first[0].value) / width;
            } else {
                slope = first[0].unk0C;
            }
            return first[0].value - (first[0].time - value) * slope;
        case 2:
            if (curve->count == 1) return keys[0].value;
            width = keys[0].time;
            range = keys[curve->count - 1].time - width;
            while (value < width) value += range;
            break;
        default:
            return 0.0f;
        }
    }
    if (curve->keys[curve->count - 1].time <= value) {
        switch (curve->after) {
        case 0:
            return curve->keys[curve->count - 1].value;
        case 1:
            if (curve->count == 1) return curve->keys[0].value;
            first = &curve->keys[curve->count - 2];
            second = &curve->keys[curve->count - 1];
            width = second->time - first->time;
            if (curve->mode == 1 && width != 0.0) {
                slope = (second->value - first->value) / width;
            } else {
                slope = second->unk08;
            }
            return second->value + (value - second->time) * slope;
        case 2:
            if (curve->count == 1) return curve->keys[0].value;
            width = curve->keys[curve->count - 1].time;
            range = width - curve->keys[0].time;
            while (width < value) value -= range;
            break;
        default:
            return 0.0f;
        }
    }
    low = 1;
    high = curve->count - 1;
    while (low < high) {
        mid = (low + high) / 2;
        first = &curve->keys[mid];
        if (value < first->time) high = mid;
        else low = mid + 1;
    }
    first = &curve->keys[low];
    second_time = first->time;
    if (value == second_time) return first->value;
    second_value = first->value;
    second_slope = first->unk0C;
    first--;
    first_time = first->time;
    first_value = first->value;
    first_slope = first->unk08;
    switch (first->mode) {
    case 0:
        return first_value;
    case 1:
        return first_value + (second_value - first_value) * (value - first_time) / (second_time - first_time);
    case 2:
        inverse = D_80220B90 / (double)(second_time - first_time);
        width = value - first_time;
        delta2 = width * width;
        delta3 = delta2 * width;
        inverse2 = inverse * inverse;
        cubic = delta3 * inverse2;
        twice = (double)cubic * 2.0 * (double)inverse;
        triple = (double)delta2 * D_80220B98 * (double)inverse2;
        quadratic = delta2 * inverse;
        part = cubic - quadratic;
        return (twice - triple) * first_value + first_value
            + second_value * (-twice + triple)
            + first_slope * (part - quadratic + width)
            + second_slope * part;
    default:
        return 0.0f;
    }
}

static inline void e06_apply_matrix_values(float *values, float matrix[4][4])
{
    func_00022e90(matrix, values[3], values[4], values[5]);
    matrix[0][0] *= values[0];
    matrix[0][1] *= values[0];
    matrix[0][2] *= values[0];
    matrix[1][0] *= values[1];
    matrix[1][1] *= values[1];
    matrix[1][2] *= values[1];
    matrix[2][0] *= values[2];
    matrix[2][1] *= values[2];
    matrix[2][2] *= values[2];
    matrix[3][0] = values[6];
    matrix[3][1] = values[7];
    matrix[3][2] = values[8];
}

static inline void e06_curve_apply(float value, struct Func00269F00Curve **curves,
                   E06TransformOutput *output, float *values)
{
    s32 i;
    for (i = 0; i < 10; i++) {
        if (curves[i] != 0) {
            values[i] = func_00267990(curves[i], value);
        }
    }
    e06_apply_matrix_values(values, output->m);
    output->unk40 = values[9];
}

void func_00267D98(float *values, float matrix[4][4])
{
    e06_apply_matrix_values(values, matrix);
}

void func_00267E80(float value, struct Func00269F00Curve **curves,
                   E06TransformOutput *output, float *values)
{
    e06_curve_apply(value, curves, output, values);
}

void func_00267FD0(s32 argument, E06TransformInput *input, E06TransformOutput *output)
{
    float values[10];
    float value = (float)argument / 30.0f;
    u32 item;
    u32 component;
    for (item = 0; item < input->count; item++) {
        for (component = 0; component < 9; component++) {
            values[component] = input->values[item][component];
        }
        values[9] = 1.0f;
        if (input->curves[item] != 0) {
            e06_curve_apply(value, input->curves[item], &output[item], values);
        } else {
            e06_apply_matrix_values(values, output[item].m);
            output[item].unk40 = 1.0f;
        }
    }
}

void func_002682A4(float root[4][4], E06HierarchyInput *input, E06TransformOutput *output)
{
    /* Indexed matrix-chain scratch; the frame alone does not prove the bound. */
    float (*chain[32])[4];
    float (*matrix)[4];
    u32 i;
    u32 level;
    chain[0] = root;
    for (i = 0; i < input->count; i++) {
        matrix = output[input->pairs[i].index].m;
        level = input->pairs[i].level;
        guMtxCatF(matrix, chain[level], matrix);
        chain[level + 1] = matrix;
    }
}

void func_00268358(s32 count, void **objects)
{
    s32 i;
    for (i = 0; i < count; i++) {
        if (objects[i] != 0) battle_scene_append_primary_node(objects[i]);
    }
}

void func_002683B4(s32 count, E06TransformOutput *input, E06FloatNode **nodes)
{
    s32 i;
    for (i = 0; i < count; i++, nodes++) {
        if (*nodes != 0) (*nodes)->unk08 = input->m[3][2] * 30.0f;
        input++;
    }
}

const double D_80220B60 = 3.1415926;
const double D_80220B68 = 180.0;
const double D_80220B70 = 3.1415926;
const double D_80220B78 = 180.0;
const double D_80220B80 = 3.1415926;
const double D_80220B88 = 180.0;
static const double D_80220B90 = 1.0;
static const double D_80220B98 = 3.0;
