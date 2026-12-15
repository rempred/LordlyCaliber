/*
 * Locate a cutscene pose program and read a command by index.
 * Use D_801CEEE0 to step over variable-length records and return
 * the opcode with up to three operand bytes.
 */
#include "common/types.h"

extern u8 D_801CEEE0[];

u8 *cutscene_resolve_pose_program_table(s32 program, s32 selector);

u8 *func_002A3150(s32 program, s32 table_index, s32 selector)
{
    u8 *base = cutscene_resolve_pose_program_table(program, selector);
    if (base != 0) {
        return (u8 *)(((s32 *)base)[table_index] + (s32)base);
    }
    return 0;
}

s32 func_002a3198(s32 program, s32 table_index, s32 wanted_index, s32 selector,
                  u8 *out0, u8 *out1, u8 *out2)
{
    u8 *base;
    u8 *record;
    u32 record_index;
    u32 record_count;
    u32 record_offset;
    s32 record_size;
    u32 stack_shape[2]; /* Retain the original KMC frame size. */

    base = cutscene_resolve_pose_program_table(program, selector);
    if (base != 0) {
        record_offset = ((u32 *)base)[table_index];
        record = (u8 *)(record_offset + (u32)base);
    } else {
        record = (u8 *)0;
    }

    record_count = *record++;
    record_index = 0;
    if (record_count != 0) {
        do {
            if (record_index == (u32)wanted_index) {
                record_size = D_801CEEE0[*record];
                switch (record_size) {
                case 2:
                    if (out0 != 0) {
                        *out0 = ((volatile u8 *)record)[1];
                    }
                    break;
                case 3:
                    if (out0 != 0) {
                        *out0 = ((volatile u8 *)record)[1];
                    }
                    if (out1 != 0) {
                        *out1 = ((volatile u8 *)record)[2];
                    }
                    break;
                case 4:
                    if (out0 != 0) {
                        *out0 = ((volatile u8 *)record)[1];
                    }
                    if (out1 != 0) {
                        *out1 = ((volatile u8 *)record)[2];
                    }
                    if (out2 != 0) {
                        *out2 = ((volatile u8 *)record)[3];
                    }
                    break;
                }
                return ((volatile u8 *)record)[0];
            }
            record_index++;
            record += D_801CEEE0[*record];
        } while (record_index < record_count);
    }
    return 0;
}
