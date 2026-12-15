/*
 * Manage the pool of animated effect objects. Group updates
 * by callback, dispatch commands selected by D_80220240
 * and advance, loop or retire each object's animation.
 */
#include "game/effect_runtime_e03_internal.h"

typedef struct E03CommandPair {
    u16 mask_00;
    u16 command_02;
} E03CommandPair;

extern E03CommandPair D_80220240[3];

void *D_80220D60;
u16 D_80220D64;
s32 D_80220D68;
E03Pool94 *D_80220D6C;
E03Pool94 **D_80220D70;

void func_00261E90(void)
{
    E03Pool94 *record;
    s32 index;

    D_80220D68 = 32;
    D_80220D60 = resource_alloc(0x1300);
    D_80220D6C = D_80220D60;
    D_80220D70 = (E03Pool94 **)&D_80220D6C[D_80220D68];
    for (index = 0; index < D_80220D68; index++) {
        D_80220D6C[index].callback_04 = 0;
    }

    record = D_80220D6C;
    D_80220D64 = 0;
    for (index = 0; index < D_80220D68 - 1; index++, record++) {
        record->next_00 = index + 1;
    }
    record->next_00 = 0xFFFF;
}

void func_00261F60(void)
{
    resource_free(D_80220D60);
}

void func_00261F84(void)
{
    E03Pool94 *record;
    E03Pool94 *other;
    s32 count;
    s32 used;
    s32 index;
    s32 other_index;
    s32 pair_index;
    u32 flags;

    count = D_80220D68;
    record = D_80220D6C;
    for (index = 0; index < count; index++, record++) {
        record->flags_0A &= 0xFFFE;
    }

    used = 0;
    record = D_80220D6C;
    /* Advancing the record first retains the original branch-delay scheduling. */
    for (index = 0; index < D_80220D68; record++, index++) {
        if (record->callback_04 != 0 && !(record->flags_0A & 1)) {
            D_80220D70[used] = record;
            used++;
            record->flags_0A |= 1;
            for (other_index = index + 1, other = record + 1;
                 other_index < D_80220D68; other_index++, other++) {
                if (other->callback_04 == record->callback_04) {
                    D_80220D70[used] = other;
                    used++;
                    other->flags_0A |= 1;
                }
            }
        }
    }
    if (used < D_80220D68) {
        D_80220D70[used] = 0;
    }

    for (index = 0; index < D_80220D68; index++) {
        record = D_80220D70[index];
        if (record == 0) {
            break;
        }
        flags = record->flags_08;
        if (flags & 0x8000) {
            if (flags & 0x4000) {
                record->callback_04(2, record);
                record->callback_04 = 0;
                func_002622B4(record);
            } else {
                record->callback_04(1, record);
                record->flags_08 |= 0x4000;
            }
        } else {
            for (pair_index = 0; pair_index < 3; pair_index++) {
                if (D_80220240[pair_index].mask_00 & flags) {
                    record->callback_04(D_80220240[pair_index].command_02,
                                        record);
                }
            }
            if (!(record->flags_0A & 0x2000)) {
                record->field_10++;
                if (record->flags_0A & 0x0200) {
                    if (record->field_18 < record->field_10) {
                        record->field_10 = record->field_14;
                    }
                } else if (func_002623E0(record)) {
                    if (record->flags_0A & 0x8000) {
                        func_002623C4(record);
                    } else if (record->flags_0A & 0x4000) {
                        record->field_10 = 0;
                    } else {
                        record->field_10 = record->callback_04(6, record);
                    }
                }
            }
        }
    }
}

void *func_00262264(void)
{
    E03Pool94 *record;

    if (D_80220D64 != 0xFFFF) {
        record = &D_80220D6C[D_80220D64];
        D_80220D64 = record->next_00;
    } else {
        for (;;) {
        }
    }
    return record;
}

void func_002622B4(void *record_view)
{
    E03Pool94 *record = record_view;
    record->callback_04 = 0;
    record->next_00 = D_80220D64;
    D_80220D64 = record - D_80220D6C;
}

void func_00262308(void *record_view)
{
    E03Pool94 *record = record_view;

    record->flags_08 = 7;
    record->callback_04 = 0;
    record->flags_0A = 0;
    record->field_0C = 0x708;
    record->field_10 = 0;
}

void *func_00262328(void *callback)
{
    E03Pool94 *record;

    if (D_80220D64 != 0xFFFF) {
        record = &D_80220D6C[D_80220D64];
        D_80220D64 = record->next_00;
    } else {
        for (;;) {
        }
    }
    if (record != 0) {
        record->flags_08 = 7;
        record->callback_04 = 0;
        record->flags_0A = 0;
        record->field_0C = 0x708;
        record->field_10 = 0;
        record->callback_04 = (E03Callback94)callback;
        ((E03Callback94)callback)(0, record);
    }
    return record;
}

void func_002623C4(void *record_view)
{
    E03Pool94 *record = record_view;

    record->flags_0A &= 0x3FFF;
    record->flags_08 |= 0x8000;
}

int func_002623E0(void *record_view)
{
    E03Pool94 *record = record_view;

    return record->field_10 >= record->callback_04(6, record);
}

void func_0026241C(void *record_view, int first, int last)
{
    E03Pool94 *record = record_view;

    record->field_14 = first;
    record->field_18 = last;
    record->flags_0A |= 0x200;
}

void func_00262434(void *record_view)
{
    E03Pool94 *record = record_view;
    record->flags_0A &= 0xFDFF;
}
