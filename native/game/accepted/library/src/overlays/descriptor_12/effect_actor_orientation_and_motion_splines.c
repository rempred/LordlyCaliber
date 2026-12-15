/*
 * Build transforms from actor facing and position, and apply
 * child poses. Prepare and sample cubic splines with func_0026C9CC
 * and func_0026CBDC for effect paths and battle motion.
 */
#include "common/bcopy.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/combat_selector.h"
#include "game/effect_math_e04.h"

typedef struct {
    float x;
    float y;
    float z;
} E04Vec3;

extern float D_80220610;
extern float D_80220614;
extern float D_80220618;
extern float D_801D06F0;
extern float D_801D0740;
extern float D_801D0764;
/* Only the halfword store widths are established for these two globals. */
extern unsigned short D_801D0820;
extern unsigned short D_801D071C;

extern void guMtxIdentF(float [4][4]);
extern int func_0025F770(void *);
extern int func_0025F7C0(void *);
extern int func_0025F798(void *);
extern void *battle_roster_lookup_actor(unsigned int);
extern void *resource_alloc(unsigned int);
extern void *resource_free(void *);

void func_0026C1F0(void *firstView, void *secondView, void *matrixView)
{
    E04Vec3 *first = firstView;
    E04Vec3 *second = secondView;
    float (*matrix)[4] = matrixView;
    E04Vec3 temporary;

    temporary.x = -first->x;
    temporary.y = -first->y;
    temporary.z = -first->z;
    func_0025F530(&temporary, second, matrix);
}

#define BUILD_BASIS_MATRIX(direction, transform) { \
    float basis[3][3]; \
    int row; \
    int column; \
    int i; \
    basis[2][0] = (direction)->x; \
    basis[2][1] = (direction)->y; \
    basis[2][2] = (direction)->z; \
    func_0025EFC8((E04Vec3 *)basis[2]); \
    basis[1][0] = 0.0f; \
    basis[1][1] = 1.0f; \
    basis[1][2] = 0.0f; \
    func_0025EEF8(basis[1], basis[2], basis[0]); \
    func_0025EEF8(basis[2], basis[0], basis[1]); \
    guMtxIdentF(transform); \
    for (row = 0, i = 0; row < 3; row++) { \
        for (column = 0; column < 3; column++) { \
            (transform)[row][column] = ((float *)basis)[i++]; \
        } \
    } \
}

static inline void build_basis_matrix(E04Vec3 *vector, float matrix[4][4])
{
    BUILD_BASIS_MATRIX(vector, matrix);
}

void func_0026C230(void *vectorView, void *matrixView)
{
    E04Vec3 *vector = vectorView;
    float (*matrix)[4] = matrixView;

    BUILD_BASIS_MATRIX(vector, matrix);
}

#undef BUILD_BASIS_MATRIX

void func_0026C310(void *vectorView, void *matrixView)
{
    E04Vec3 *vector = vectorView;
    float (*matrix)[4] = matrixView;
    E04Vec3 temporary;

    temporary.x = -vector->x;
    temporary.y = -vector->y;
    temporary.z = -vector->z;
    build_basis_matrix(&temporary, matrix);
}

void func_0026C3F8(void *matrixView)
{
    float (*matrix)[4] = matrixView;
    E04Vec3 temporary;

    temporary.x = -D_80220610;
    temporary.y = -D_80220614;
    temporary.z = -D_80220618;
    build_basis_matrix(&temporary, matrix);
}

static __inline__ void e04_flag_vector(void *actor, E04Vec3 *output)
{
    int side_one = battle_actor_is_side_one(actor);

    if (side_one != battle_actor_has_flag_5(actor)) {
        output->x = 1.0f;
    } else {
        output->x = -1.0f;
    }
    output->y = 0.0f;
    output->z = 0.0f;
}

void func_0026C4EC(void *actor, void *outputView)
{
    e04_flag_vector(actor, outputView);
}

void func_0026C55C(void *actor, void *matrixView)
{
    float (*matrix)[4] = matrixView;
    E04Vec3 temporary;

    e04_flag_vector(actor, &temporary);
    build_basis_matrix(&temporary, matrix);
}

static __inline__ void build_negated_basis_matrix(E04Vec3 *vector, float matrix[4][4])
{
    E04Vec3 temporary;

    temporary.x = -vector->x;
    temporary.y = -vector->y;
    temporary.z = -vector->z;
    build_basis_matrix(&temporary, matrix);
}

void func_0026C684(void *actor, void *matrixView)
{
    float (*matrix)[4] = matrixView;
    E04Vec3 temporary;

    e04_flag_vector(actor, &temporary);
    build_negated_basis_matrix(&temporary, matrix);
}

void func_0026C7C4(void *object, void *outputView)
{
    E04Vec3 *output = outputView;
    output->x = (float)func_0025F770(object);
    output->z = (float)func_0025F7C0(object);
    output->y = (float)func_0025F798(object);
}

void func_0026C834(unsigned int actor_index, void *outputView)
{
    E04Vec3 *output = outputView;
    void *actor = battle_roster_lookup_actor(actor_index);

    output->x = (float)func_0025F770(actor);
    output->z = (float)func_0025F7C0(actor);
    output->y = (float)func_0025F798(actor);
}

void func_0026C8AC(void **objects, unsigned int value)
{
    unsigned int i;

    for (i = 0; i < 3; i++) {
        if (objects[i] != 0) {
            func_001F0E64(
                (Func001F0E64Record *)((unsigned char *)objects[i] + 0x44),
                value);
        }
    }
}

void func_0026C90C(unsigned int actor_index, unsigned int value)
{
    BattleRosterRecord *actor = battle_roster_lookup_actor(actor_index);
    unsigned int child_index;

    for (child_index = 0; child_index < 3; child_index++) {
        if (actor->primary_children[child_index] != 0) {
            func_001F0E64(
                (Func001F0E64Record *)((unsigned char *)actor->primary_children[child_index] + 0x44),
                value);
        }
    }
}

void func_0026C970(void **objects, void *destination)
{
    bcopy((unsigned char *)objects[0] + 0x44, destination, 0x50);
}

void func_0026C994(unsigned int actor_index, void *destination)
{
    BattleRosterRecord *actor = battle_roster_lookup_actor(actor_index);

    bcopy((unsigned char *)actor->primary_children[0] + 0x44, destination, 0x50);
}

void func_0026C9CC(int count, float *knots, float *samples, float *output)
{
    void *allocation;
    float *intervals;
    float *work;
    int i;

    /* In the accepted placement, each guard jumps to its own instruction. */
    if (count < 3) {
        for (;;) {
        }
    }
    allocation = resource_alloc((unsigned int)count * 8);
    if (allocation == 0) {
        for (;;) {
        }
    }
    intervals = allocation;
    work = (float *)allocation + count;
    output[0] = 0.0f;
    output[count - 1] = 0.0f;
    for (i = 0; i < count - 1; i++) {
        intervals[i] = knots[i + 1] - knots[i];
        work[i + 1] = (samples[i + 1] - samples[i]) / intervals[i];
    }
    output[1] = work[2] - work[1] - intervals[0] * output[0];
    work[1] = 2.0f * (knots[2] - knots[0]);
    for (i = 1; i < count - 2; i++) {
        float ratio = intervals[i] / work[i];

        output[i + 1] = work[i + 2] - work[i + 1] - output[i] * ratio;
        work[i + 1] = 2.0f * (knots[i + 2] - knots[i]) - intervals[i] * ratio;
    }
    /* The retail body contains both this subtraction and the backward pass. */
    output[count - 2] -= intervals[count - 2] * output[count - 1];
    for (i = count - 2; i > 0; i--) {
        output[i] = (output[i] - intervals[i] * output[i + 1]) / work[i];
    }
    resource_free(allocation);
}

float func_0026CBDC(float value, int count, float *knots, float *samples, float *coefficients)
{
    int lower = 0;
    int upper = count - 1;
    int middle;
    float offset;
    float width;

    while (lower < upper) {
        middle = (lower + upper) / 2;
        if (knots[middle] < value) {
            lower = middle + 1;
        } else {
            upper = middle;
        }
    }
    lower -= lower > 0;
    offset = value - knots[lower];
    width = knots[lower + 1] - knots[lower];
    return (((coefficients[lower + 1] - coefficients[lower]) * offset / width
             + 3.0f * coefficients[lower]) * offset
            + ((samples[lower + 1] - samples[lower]) / width
               - (2.0f * coefficients[lower] + coefficients[lower + 1]) * width)) * offset
           + samples[lower];
}

void func_0026CCB4(float first, float second, float third, int value)
{
    unsigned int inverse = 255u - (unsigned int)value;

    D_801D06F0 = first;
    D_801D0740 = second;
    D_801D0764 = third;
    D_801D0820 = value;
    D_801D071C = inverse;
}
