/*
 * Stage Ice Blast, Ice Field and Slumber Mist. Move Ice Blast
 * objects toward the target with func_00276fe0 and coordinate
 * the paired Ice Field tasks with delayed contacts.
 */
#include "common/types.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_presentation_p06_internal.h"

typedef struct P06Object76FE0 {
    u8 unknown_00[0x1C];
    float value_1C[4][4];
} P06Object76FE0;

typedef struct P06State76FE0 {
    u8 *value_00, *value_04;
    float value_08;
    P06Vec3 value_0C;
    float value_18[4][4];
    P06Vec3 value_58;
    s16 value_64, value_66;
    P06Vec3 value_68;
    P06Object76FE0 *value_74;
} P06State76FE0;

/* Scalar accesses keep the shared pointer loads and stores in retail order. */
typedef struct P06State77568 { u8 *value_00, *value_04; } P06State77568;
typedef struct P06State77714 { u8 *value_00, *value_04; } P06State77714;
typedef struct P06State778D4 { u8 *value_00, *value_04; } P06State778D4;
typedef struct P06State77A40 { u8 *value_00, *value_04; } P06State77A40;

typedef struct P04PointersState {
    u8 *context;
    u8 *pointer;
} P04PointersState;
typedef struct P06State77CCC { u8 *value_00, *value_04; } P06State77CCC;
typedef struct P06State77D60 { u8 *value_00, *value_04; } P06State77D60;
typedef struct P06State77E28 { u8 *value_00, *value_04; } P06State77E28;
typedef struct P06State77EBC { u8 *value_00, *value_04; } P06State77EBC;

extern u8 *p06_pointer_80220F68;
extern u8 *p06_pointer_80220F6C;
extern u8 p06_data_80225730[];
extern u8 p06_data_80225736[];
extern u8 p06_data_8022573C[];
extern u8 p06_data_80225742[];
extern u8 p06_data_80225748[];
extern u8 *p01_context_80220F68;
extern u8 *p01_pointer_80220F6C;
extern u8 D_80225772[];
extern u8 p06_data_8022574E[];
extern u8 p06_data_80225754[];
extern u8 p06_data_80225760[];
extern u8 p06_data_80225766[];

float sinf(float);
float func_00020bf0(float);
void mtx_apply_vec3(float [4][4], float, float, float, float *, float *, float *);

s32 func_00276fe0(u16 message, P06State76FE0 *state)
{
    P06Vec3 origin, target, offsetPosition, spawnPosition, targetDelta, originDelta, destination;

    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024C204(state->value_00, (struct P01Vec3 *)&origin, 0);
        func_0024BF04(state->value_04[0], (struct P01Vec3 *)&target, 0);
        origin.y = 0.0f;
        target.y = 0.0f;
        func_0024C7A4(&state->value_68, &target, &origin);
        func_0026C230(&state->value_68, state->value_18);
        func_0024C204(state->value_00, (struct P01Vec3 *)&state->value_0C, 0x20);
        state->value_0C.y += 30.0f;
        func_0025F150(state->value_18, &state->value_0C);
        state->value_08 = 0.0f;
        func_00262830(0x1001);
        break;
    case 0x1001: {
        float radians = state->value_08;
        float x, z;
        /* Keep this case-local angle-to-radian phase in its original carrier. */
        radians *= 0.017453292f;
        x = sinf(radians) * 10.0f;
        z = func_00020bf0(radians) * 10.0f;
        mtx_apply_vec3(state->value_18, 0.0f, x, z, &offsetPosition.x, &offsetPosition.y, &offsetPosition.z);
        func_0024D180(&offsetPosition, p06_data_80225730);
        func_00262830(0x1002);
        break;
    }
    case 0x1002:
        func_0024BF04(state->value_04[0], (struct P01Vec3 *)&spawnPosition, 0x10);
        state->value_74 = func_0024D180(&spawnPosition, p06_data_80225736);
        func_00262830(0x1003);
        /* Continue into this message's matrix update. */
    case 0x1003: {
        /* The raw zero word preserves the float ABI without keeping an extra
         * floating zero alive across the two transform calls. */
        union { s32 bits; float value; } zero;
        float angle, radians, x, z, next;
        float (*matrix)[4] = state->value_18;
        float (*objectMatrix)[4] = state->value_74->value_1C;

        zero.bits = 0;
        angle = state->value_08;
        radians = angle * 0.017453292f;
        next = angle + 15.0f;
        x = sinf(radians) * 10.0f;
        z = func_00020bf0(radians) * 10.0f;
        mtx_apply_vec3(matrix, zero.value, x, z,
                       &state->value_58.x, &state->value_58.y, &state->value_58.z);
        if (270.0f <= next) {
            next = 270.0f;
            func_0024BF04(state->value_04[0], (struct P01Vec3 *)&targetDelta, 0);
        } else {
            radians = next * 0.017453292f;
            x = sinf(radians) * 10.0f;
            z = func_00020bf0(radians) * 10.0f;
            mtx_apply_vec3(matrix, zero.value, x, z, &targetDelta.x, &targetDelta.y, &targetDelta.z);
        }
        targetDelta.x -= state->value_58.x;
        targetDelta.y -= state->value_58.y;
        targetDelta.z -= state->value_58.z;
        originDelta.x = state->value_0C.x - state->value_58.x;
        originDelta.y = state->value_0C.y - state->value_58.y;
        originDelta.z = state->value_0C.z - state->value_58.z;
        func_0026C1F0(&targetDelta, &originDelta, objectMatrix);
        func_0025F150(objectMatrix, &state->value_58);
        state->value_08 = next;
        if (270.0f <= next) {
            func_00262830(0x1004);
        }
        break;
    }
    case 0x1004:
        func_0024BF04(state->value_04[0], (struct P01Vec3 *)&destination, 0);
        func_0024C7A4(&state->value_68, &destination, &state->value_58);
        /* Narrow directly to the stored halfword; an intermediate int changes
         * the conversion/next-argument schedule and leaves an extra NOP. */
        state->value_64 = (s16)func_0025EF78(&state->value_68);
        state->value_66 = 0;
        func_0025EFC8(&state->value_68);
        func_00262830(0x1005);
        /* Continue with the origin movement step. */
    case 0x1005: {
        float newX, newY, newZ;
        s32 step = state->value_66 + 16;
        /* Capture the matrix destination before the clamped movement step. */
        float (*objectMatrix)[4] = state->value_74->value_1C;
        if (state->value_64 - step < 0) {
            step = state->value_64;
        }
        newX = state->value_58.x + state->value_68.x * step;
        newY = state->value_58.y + state->value_68.y * step;
        newZ = state->value_58.z + state->value_68.z * step;
        state->value_58.x = newX;
        state->value_58.y = newY;
        state->value_58.z = newZ;
        func_0025F150(objectMatrix, &state->value_58);
        state->value_66 += 4;
        if (state->value_66 >= 64) {
            state->value_66 = 64;
        }
        state->value_64 -= step;
        if (state->value_64 < 2) {
            func_00262C80();
            func_00262830(0x1006);
        } else {
            func_0024D180(&state->value_58, p06_data_8022573C);
            func_00262830(0x1005);
        }
        break;
    }
    case 0x1006:
        func_002623C4(state->value_74);
        func_00262C64(1, 0x101);
        break;
    }
    return 0;
}

s32 func_00277568(u16 message, P06State77568 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_00);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        p06_pointer_80220F68 = *(u8 **)state;
        p06_pointer_80220F6C = *(u8 **)((u8 *)state + 4);
        func_0024E9BC(0, (*(u8 **)state)[0], 0x3B);
        if (state->value_00[0] != state->value_04[0]) {
            func_00262AB0(func_00276fe0);
            func_00262C64(-1, 0x1003);
        } else {
            func_00262830(0x101);
        }
        break;
    case 0x1003:
        func_0024E9BC(0, (*(u8 **)state)[0], 0x3C);
        func_0024DA10(state->value_04[0], p06_data_80225742);
        func_0025CAF0(state->value_04[0], 15, 15);
        func_00262C64(45, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00277714(u16 message, P06State77714 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_00);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        p06_pointer_80220F68 = *(u8 **)state;
        p06_pointer_80220F6C = *(u8 **)((u8 *)state + 4);
        func_0024E9BC(0, (*(u8 **)state)[0], 0x3D);
        if (state->value_00[0] != state->value_04[0]) {
            func_00262AB0(func_00276fe0);
            func_00262C64(-1, 0x1003);
        } else {
            func_00262830(0x101);
        }
        break;
    case 0x1003:
        func_0024DA50(state->value_04[0], p06_data_80225748);
        func_0024E9BC(0, (*(u8 **)state)[0], 0x3E);
        func_0025CAF0(state->value_04[0], 5, 45);
        func_0025CB60((u32)(state->value_04 + 1), 20, 30);
        func_00262C64(60, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_002778D4(u16 message, P06State778D4 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_00);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        p06_pointer_80220F6C = *(u8 **)((u8 *)state + 4);
        func_0024E9BC(0, (*(u8 **)state)[0], 0x3F);
        func_00262AB0(func_00277CCC);
        func_00262AB0(func_00277D60);
        func_00262830(0x1003);
        break;
    case 0x1003:
        func_0025CAF0(state->value_04[0], 25, 40);
        func_0025CB60((u32)(state->value_04 + 1), 30, 20);
        func_00262C64(70, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00277A40(u16 message, P06State77A40 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p06_pointer_80220F68;
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->value_00);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        p06_pointer_80220F6C = *(u8 **)((u8 *)state + 4);
        func_0024E9BC(0, (*(u8 **)state)[0], 0x40);
        func_00262AB0(func_00277E28);
        func_00262AB0(func_00277EBC);
        func_00262830(0x1003);
        break;
    case 0x1003:
        func_0025CAF0(state->value_04[0], 5, 70);
        func_0025CB60((u32)(state->value_04 + 1), 30, 30);
        func_00262C64(80, 0x1004);
        break;
    case 0x1004:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00277BAC(u16 message, P04PointersState *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        *(u8 **)state = p01_context_80220F68;
        state->pointer = p01_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0025C8A4(state->context);
        func_00262C64(-1, 0x1002);
        break;
    case 0x1002:
        func_0024E9BC(0, state->context[0], 0x41);
        func_0024DA10(state->pointer[0], D_80225772);
        func_0025CAF0(state->pointer[0], 0x23, 0x19);
        func_00262C64(0x37, 0x1003);
        break;
    case 0x1003:
        func_002628E4(0x101);
        break;
    }
    return 0;
}

s32 func_00277CCC(u16 message, P06State77CCC *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->value_04[0], p06_data_8022574E);
        func_00262830(0x101);
        break;
    }
    return 0;
}

s32 func_00277D60(u16 message, P06State77D60 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_04 = p06_pointer_80220F6C;
        func_00262C64(10, 0x1000);
        break;
    case 0x1000:
        func_0024DC20(state->value_04[0], (struct Dc20InputRecord *)p06_data_80225754, 14);
        func_0024DA10(state->value_04[0], p06_data_80225754 + 6);
        func_00262830(0x101);
        break;
    }
    return 0;
}

s32 func_00277E28(u16 message, P06State77E28 *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_04 = p06_pointer_80220F6C;
        func_00262830(0x1000);
        break;
    case 0x1000:
        func_0024DA10(state->value_04[0], p06_data_80225760);
        func_00262830(0x101);
        break;
    }
    return 0;
}

s32 func_00277EBC(u16 message, P06State77EBC *state)
{
    switch (message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        state->value_04 = p06_pointer_80220F6C;
        func_00262C64(10, 0x1000);
        break;
    case 0x1000:
        func_0024DC20(state->value_04[0], (struct Dc20InputRecord *)p06_data_80225766, 14);
        func_0024DA10(state->value_04[0], p06_data_80225766 + 6);
        func_00262830(0x101);
        break;
    }
    return 0;
}
