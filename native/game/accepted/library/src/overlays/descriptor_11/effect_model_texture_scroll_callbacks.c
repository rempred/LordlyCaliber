/*
 * Animate texture tile bounds on effect model entries.
 * The callbacks in p01_table_8020A170 install draw routines,
 * step texture offsets and release extra resources on teardown.
 */
#include "game/boot_euler_matrix.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_model_e06_internal.h"
#include "game/effect_geometry_e05.h"

/* Each entry view ends at the last halfword these callbacks access. */
typedef struct E08Entry36 {
    void *value_00;
    u8 unknown_04[0x2C];
    u16 value_30, value_32, value_34, value_36;
} E08Entry36;

typedef struct E08Entry42 {
    void *value_00;
    u8 unknown_04[0x2C];
    void *value_30;
    u16 value_34, value_36, value_38, value_3A;
    u16 value_3C, value_3E, value_40, value_42;
} E08Entry42;

typedef struct E08Entry38 {
    void *value_00;
    u8 unknown_04[0x2C];
    u16 value_30, value_32, value_34, value_36, value_38;
} E08Entry38;

/* Keep the distinct tags required by the callback prototypes. */
typedef struct B4a0State { u8 unknown_00[0x58]; E08Entry36 **entries_58; } B4a0State;
typedef struct B5f4State { u8 unknown_00[0x58]; E08Entry36 **entries_58; } B5f4State;
typedef struct B714State { u8 unknown_00[0x58]; E08Entry36 **entries_58; } B714State;
typedef struct B7b8State { u8 unknown_00[0x58]; E08Entry36 **entries_58; } B7b8State;
typedef struct B85cState { u8 unknown_00[0x58]; E08Entry36 **entries_58; } B85cState;
typedef struct B954State { u8 unknown_00[0x58]; E08Entry42 **entries_58; } B954State;
typedef struct Bad4State { u8 unknown_00[0x58]; E08Entry36 **entries_58; } Bad4State;
typedef struct BbccState { u8 unknown_00[0x58]; E08Entry38 **entries_58; } BbccState;
typedef struct BcdcState { u8 unknown_00[0x58]; E08Entry38 **entries_58; } BcdcState;
typedef struct Be00State { u8 unknown_00[0x58]; E08Entry36 **entries_58; } Be00State;
typedef struct Bef8State { u8 unknown_00[0x58]; E08Entry38 **entries_58; } Bef8State;
typedef struct C0e4State { u8 unknown_00[0x58]; E08Entry36 **entries_58; } C0e4State;
typedef struct C1e8State { u8 unknown_00[0x58]; E08Entry36 **entries_58; } C1e8State;
typedef struct C2e8State { u8 unknown_00[0x58]; E08Entry36 **entries_58; } C2e8State;
typedef struct C3dcState { u8 unknown_00[0x58]; E08Entry42 **entries_58; } C3dcState;

extern const double D_8020A2A0, D_8020A2A8;
extern s16 D_8020A1AC[];

void func_0025B4A0(u16 command, B4a0State *state)
{
    s16 i;

    switch (command) {
    case 0: {
        E08Entry36 *entry;

        state->entries_58[0]->value_00 = (void *)func_00263F40;
        entry = state->entries_58[0];
        entry->value_32 = 0;
        entry->value_30 = 0;
        entry->value_36 = 31;
        entry->value_34 = 31;
        for (i = 1; i < 3; i++) {
            E08Entry36 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_34 = 15;
            entry->value_36 = entry->value_32 + 31;
        }
        break;
    }
    case 2: {
        E08Entry36 *entry;

        entry = state->entries_58[0];
        entry->value_30 = (entry->value_30 - 2) & 31;
        entry->value_34 = entry->value_30 + 31;
        entry->value_36 = entry->value_32 + 31;
        for (i = 1; i < 3; i++) {
            E08Entry36 *entry = state->entries_58[i];
            entry->value_30 = (entry->value_30 + 2) & 31;
            entry->value_34 = entry->value_30 + 15;
            entry->value_36 = entry->value_32 + 31;
        }
        break;
    }
    case 1:
        break;
    }
}

void func_0025B5F4(u16 command, B5f4State *state)
{
    s16 i;

    switch (command) {
    case 0:
        for (i = 1; i < 3; i++) {
            E08Entry36 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_34 = 15;
            entry->value_36 = entry->value_32 + 31;
        }
        break;
    case 2:
        for (i = 1; i < 3; i++) {
            E08Entry36 *entry = state->entries_58[i];

            entry->value_30 += 2;
            entry->value_32++;
            entry->value_30 &= 15;
            entry->value_32 &= 31;
            entry->value_34 = entry->value_30 + 15;
            entry->value_36 = entry->value_32 + 31;
        }
        break;
    case 1:
        break;
    }
}

void func_0025B714(u16 command, B714State *state)
{
    switch (command) {
    case 0: {
        E08Entry36 *entry;

        state->entries_58[0]->value_00 = (void *)func_00263F40;
        entry = state->entries_58[0];
        entry->value_32 = 0;
        entry->value_30 = 0;
        entry->value_36 = 15;
        entry->value_34 = 15;
        break;
    }
    case 2: {
        E08Entry36 *entry = state->entries_58[0];

        entry->value_32 = (entry->value_32 - 2) & 31;
        entry->value_34 = entry->value_30 + 15;
        entry->value_36 = entry->value_32 + 15;
        break;
    }
    case 1:
        break;
    }
}

void func_0025B7B8(u16 command, B7b8State *state)
{
    switch (command) {
    case 0: {
        E08Entry36 *entry;

        state->entries_58[4]->value_00 = (void *)func_00263F40;
        entry = state->entries_58[4];
        entry->value_32 = 0;
        entry->value_30 = 0;
        entry->value_36 = 15;
        entry->value_34 = 15;
        break;
    }
    case 2: {
        E08Entry36 *entry = state->entries_58[4];

        entry->value_32 = (entry->value_32 - 2) & 31;
        entry->value_34 = entry->value_30 + 15;
        entry->value_36 = entry->value_32 + 15;
        break;
    }
    case 1:
        break;
    }
}

void func_0025B85C(u16 command, B85cState *state)
{
    s16 i;

    switch (command) {
    case 0:
        for (i = 2; i < 16; i++) {
            E08Entry36 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_36 = 15;
            entry->value_34 = 15;
        }
        break;
    case 2:
        for (i = 2; i < 16; i++) {
            E08Entry36 *entry = state->entries_58[i];

            entry->value_32 = (entry->value_32 - 2) & 31;
            entry->value_34 = entry->value_30 + 15;
            entry->value_36 = entry->value_32 + 15;
        }
        break;
    case 1:
        break;
    }
}

void func_0025B954(u16 command, B954State *state)
{
    s16 i;

    switch (command) {
    case 1:
        for (i = 5; i < 13; i++) {
            func_00260C24(state->entries_58[i]->value_30);
        }
        break;
    case 0:
        for (i = 5; i < 13; i++) {
            E08Entry42 *entry = state->entries_58[i];

            entry->value_00 = (void *)func_00264f24;
            entry->value_3E = 0;
            entry->value_3C = 0;
            entry->value_36 = 0;
            entry->value_34 = 0;
            entry->value_42 = 31;
            entry->value_40 = 31;
            entry->value_3A = 31;
            entry->value_38 = 31;
            entry->value_30 = func_00261560(2);
        }
        break;
    case 2:
        for (i = 5; i < 13; i++) {
            E08Entry42 *entry = state->entries_58[i];
            u32 value36 = entry->value_36;
            u32 value3E = entry->value_3E;

            /* Keep the paired loaded words until the halfword stores. */
            entry->value_36 = value36 + 4;
            entry->value_3A = value36 + 35;
            entry->value_3E = value3E + 6;
            entry->value_42 = value3E + 37;
        }
        break;
    }
}

void func_0025BAD4(u16 command, Bad4State *state)
{
    s16 i;

    switch (command) {
    case 0:
        for (i = 0; i < 2; i++) {
            E08Entry36 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_36 = 15;
            entry->value_34 = 15;
        }
        break;
    case 2:
        for (i = 0; i < 2; i++) {
            E08Entry36 *entry = state->entries_58[i];

            entry->value_32 = (entry->value_32 + 2) & 31;
            entry->value_34 = entry->value_30 + 15;
            entry->value_36 = entry->value_32 + 15;
        }
        break;
    case 1:
        break;
    }
}

void func_0025BBCC(u16 command, BbccState *state)
{
    s16 i;

    switch (command) {
    case 0:
        for (i = 2; i < 10; i++) {
            E08Entry38 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_36 = 31;
            entry->value_34 = 31;
            entry->value_38 = 0;
        }
        break;
    case 2:
        for (i = 2; i < 10; i++) {
            E08Entry38 *entry = state->entries_58[i];

            if ((u32)(entry->value_38++ - 24) < 14) {
                entry->value_30 = (entry->value_30 + 1) & 31;
                entry->value_34 = entry->value_30 + 31;
                entry->value_36 = entry->value_32 + 31;
            }
        }
        break;
    case 1:
        break;
    }
}

void func_0025BCDC(u16 command, BcdcState *state)
{
    s16 i;

    switch (command) {
    case 0:
        for (i = 0; i < 2; i++) {
            E08Entry38 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_34 = 15;
            entry->value_38 = 0;
            entry->value_36 = entry->value_32 + 31;
        }
        break;
    case 2:
        for (i = 0; i < 2; i++) {
            E08Entry38 *entry = state->entries_58[i];

            entry->value_30 = (entry->value_30 + 2) & 15;
            entry->value_34 = entry->value_30 + 15;
            if ((u32)(entry->value_38 - 3) < 7) {
                entry->value_32 = (entry->value_32 - 2) & 31;
                entry->value_36 = entry->value_32 + 31;
            }
            entry->value_38++;
        }
        break;
    case 1:
        break;
    }
}

void func_0025BE00(u16 command, Be00State *state)
{
    s16 i;

    switch (command) {
    case 0:
        for (i = 0; i < 2; i++) {
            E08Entry36 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_36 = 31;
            entry->value_34 = 31;
        }
        break;
    case 2:
        for (i = 0; i < 2; i++) {
            E08Entry36 *entry = state->entries_58[i];

            entry->value_32 = (entry->value_32 + 4) & 31;
            entry->value_34 = entry->value_30 + 31;
            entry->value_36 = entry->value_32 + 31;
        }
        break;
    case 1:
        break;
    }
}

void func_0025BEF8(u16 command, Bef8State *state)
{
    s16 i;

    switch (command) {
    case 0:
        for (i = 1; i < 3; i++) {
            E08Entry38 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_36 = 15;
            entry->value_34 = 15;
            entry->value_38 = 0;
        }
        break;
    case 2:
        for (i = 1; i < 3; i++) {
            E08Entry38 *entry = state->entries_58[i];

            if ((s16)entry->value_38 < 46) {
                entry->value_30 = (s32)(sinf((float)(
                    (double)((s16)entry->value_38 * 8) /
                    D_8020A2A0 * D_8020A2A8)) * 8.0f);
                entry->value_32 = (s32)(func_00020bf0((float)(
                    (double)((s16)entry->value_38 * 8) /
                    D_8020A2A0 * D_8020A2A8)) * 8.0f);
                entry->value_30 &= 15;
                entry->value_32 &= 15;
                entry->value_38++;
                entry->value_34 = entry->value_30 + 15;
                entry->value_36 = entry->value_32 + 15;
            }
        }
        break;
    case 1:
        break;
    }
}

void func_0025C0E4(u16 command, C0e4State *state)
{
    s16 i;

    switch (command) {
    case 0:
        for (i = 17; i < 21; i++) {
            E08Entry36 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_36 = 31;
            entry->value_34 = 31;
        }
        break;
    case 2:
        for (i = 17; i < 21; i++) {
            E08Entry36 *entry = state->entries_58[i];

            entry->value_32 = (entry->value_32 + 4) & 31;
            entry->value_30 = (entry->value_30 + 4) & 31;
            entry->value_34 = entry->value_30 + 31;
            entry->value_36 = entry->value_32 + 31;
        }
        break;
    case 1:
        break;
    }
}

void func_0025C1E8(u16 command, C1e8State *state)
{
    s16 i;

    switch (command) {
    case 0:
        for (i = 0; i < 8; i++) {
            E08Entry36 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_34 = 7;
            entry->value_36 = entry->value_32 + 31;
        }
        break;
    case 2:
        for (i = 0; i < 8; i++) {
            E08Entry36 *entry = state->entries_58[i];

            entry->value_32 = (entry->value_32 + 2) & 31;
            entry->value_34 = entry->value_30 + 7;
            entry->value_36 = entry->value_32 + 31;
        }
        break;
    case 1:
        break;
    }
}

void func_0025C2E8(u16 command, C2e8State *state)
{
    s16 i;

    switch (command) {
    case 0:
        for (i = 2; i < 4; i++) {
            E08Entry36 *entry;

            state->entries_58[i]->value_00 = (void *)func_00263F40;
            entry = state->entries_58[i];
            entry->value_32 = 0;
            entry->value_30 = 0;
            entry->value_36 = 31;
            entry->value_34 = 31;
        }
        break;
    case 2:
        for (i = 2; i < 4; i++) {
            E08Entry36 *entry = state->entries_58[i];

            entry->value_30 = (entry->value_30 + 1) & 31;
            entry->value_34 = entry->value_30 + 31;
            entry->value_36 = entry->value_32 + 31;
        }
        break;
    case 1:
        break;
    }
}

void func_0025C3DC(u16 command, C3dcState *state)
{
    /* Separate cursors retain each walk's original allocation and lifetime. */
    s16 *index0;
    s16 *index1;
    s16 *index2;
    E08Entry42 *entry0;
    E08Entry42 *entry2;
    u32 value3E;
    u32 value31;
    void *value00;

    switch (command) {
    case 0: {
        if (D_8020A1AC[0] >= 0) {
            /* Keep the common value and code address ahead of the cursor. */
            value31 = 31;
            value00 = (void *)func_00264f24;
            index0 = D_8020A1AC;
            do {
                entry0 = state->entries_58[*index0];

                entry0->value_00 = value00;
                entry0->value_36 = 0;
                entry0->value_34 = 0;
                entry0->value_3A = value31;
                entry0->value_38 = value31;
                entry0->value_3E = 0;
                entry0->value_3C = 0;
                entry0->value_42 = value31;
                entry0->value_40 = value31;
                entry0->value_30 = func_00261560(1);
                index0++;
            } while (*index0 >= 0);
        }
        break;
    }
    case 1: {
        if (D_8020A1AC[0] >= 0) {
            index1 = D_8020A1AC;
            do {
                func_00260C24(state->entries_58[*index1]->value_30);
                index1++;
            } while (*index1 >= 0);
        }
        break;
    }
    case 2: {
        if (D_8020A1AC[0] >= 0) {
            index2 = D_8020A1AC;
            do {
                entry2 = state->entries_58[*index2];

                /* The original performs this halfword load/store unchanged. */
                entry2->value_36 = entry2->value_36;
                value3E = entry2->value_3E;
                entry2->value_34 += 2;
                entry2->value_3E = value3E + 2;
                entry2->value_42 = value3E + 33;
                entry2->value_38 = entry2->value_34 + 31;
                entry2->value_3A = entry2->value_36 + 31;
                index2++;
            } while (*index2 >= 0);
        }
        break;
    }
    }
}
