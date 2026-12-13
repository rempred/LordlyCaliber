#include "common/types.h"
#include "game/battle_scene_color.h"

typedef struct RecordValue {
    u8 unknown00[4];
    s32 value04;
} RecordValue;

typedef struct ResultRecord {
    u16 state;
    u16 flags;
    RecordValue *value04;
    s32 value08;
    s16 code;
    u8 byte0E;
    u8 components[3];
    u8 byte12;
    u8 pad13;
} ResultRecord;

extern u8 D_80220DB8[];

s32 D_80220DB0;
ResultRecord *D_80220E08;

extern s16 D_80220078[][3];
extern s32 D_801CEAB0;
extern u8 D_800E9C12;
extern s32 D_8021FCC0[];
extern u8 D_8021FEE0[];

extern void bzero(void *memory, s32 bytes);
extern void func_00260210(u16 *source);
extern void battle_call_callback_f3(s32 value);
extern void *func_00262910(void *value, void *argument);

void func_00263190(void)
{
    *(s32 *)0x80220DB0 = 0;
    *(s32 *)0x80220E08 = 0;
    bzero(D_80220DB8, 0x50);
    *(s32 *)0x80221030 = 0;
}

void func_002631CC(void)
{
    u16 values[5];
    u16 restore[5];
    ResultRecord *record = (ResultRecord *)D_80220DB8;
    s32 slot = 0;
    s32 i;

    for (; slot < 4; slot++, record++) {
        if (record->state != 0) {
            switch (record->state) {
            case 1:
                if (record == D_80220E08) {
                    values[0] = 10;
                    for (i = 0; i < 3; i++) {
                        values[i + 1] = record->components[i] * D_80220078[D_801CEAB0][i] / 100;
                        if ((s16)values[i + 1] < 0) {
                            values[i + 1] = 0;
                        } else if ((s16)values[i + 1] >= 255) {
                            values[i + 1] = 255;
                        }
                    }
                    /* Retail does not write values[4] before this call. */
                    func_00260210(values);
                }
                /* Fall through to advance the state. */
            case 3:
            case 4:
                record->state++;
                break;
            case 2:
                if (record->value04->value04 != record->value08) {
                    record->state++;
                }
                break;
            case 5:
                if (record == D_80220E08) {
                    restore[0] = 10;
                    restore[1] = (u8)func_001FFBFC();
                    restore[2] = (u8)func_001FFCC8();
                    restore[3] = (u8)func_001FFDA4();
                    restore[4] = 255;
                    func_00260210(restore);
                }
                battle_call_callback_f3(record->byte0E);
                *(float *)0x801D0768 = (float)*(s32 *)0x801D0838;
                *(float *)0x801D0718 = (float)*(s32 *)0x801D0734;
                record->state = 0;
                *(s16 *)0x801D0820 = 0;
                *(float *)0x801D0814 = (float)*(s32 *)0x801D070C;
                *(s16 *)0x801D071C = 255;
                break;
            }
        }
    }
}

void func_00263400(s16 code, u8 *first, u8 *second, u8 *third)
{
    s32 slot = D_80220DB0;
    s16 previousCode = 0;
    ResultRecord *record = (ResultRecord *)D_80220DB8 + slot;
    u8 *flag;
    s32 *entry;
    s32 *table;
    s32 lookupCode;
    RecordValue *result;
    s32 entryValue;
    s32 metadataOffset;
    s32 i;
    ResultRecord *walk;

    D_80220DB0 = slot + 1;
    if (D_80220DB0 >= 4) {
        D_80220DB0 = 0;
    }
    if (record->state != 0) {
        for (;;) {
        }
    }
    bzero(record, sizeof(*record));
    flag = &D_800E9C12;
    if (*flag != 1) {
        previousCode = code;
        code = 0x87;
    }
    record->code = code;
    /* KMC needs the volatile byte view to retain the retail reload.
     * The original flag declaration remains unknown. */
    if (*(volatile u8 *)flag != 1) {
        *(u8 **)0x80220F68 = first;
        *(u8 **)0x80220F6C = second;
        *(s16 *)0x80220F70 = previousCode;
    } else if ((u16)(code - 0x61) < 0x24) {
        *(u8 **)0x80220F68 = first;
        *(u8 **)0x80220F6C = second;
        *(u8 **)0x80220F70 = third;
        *(s16 *)0x80220F74 = code;
    } else {
        *(u8 **)0x80220F68 = first;
        *(u8 **)0x80220F6C = second;
        *(s16 *)0x80220F70 = code;
        *(s32 *)0x8020A2D0 = code;
    }
    lookupCode = code;
    table = D_8021FCC0;
    entry = &table[lookupCode];
    result = func_00262910((void *)*entry, 0);
    entryValue = *entry;
    record->value04 = result;
    record->value08 = entryValue;
    record->byte0E = first[0];
    metadataOffset = lookupCode * 3;
    record->components[0] = D_8021FEE0[metadataOffset];
    record->components[1] = D_8021FEE0[metadataOffset + 1];
    record->components[2] = D_8021FEE0[metadataOffset + 2];
    record->byte12 = 0xFF;
    if ((u16)code < 0x5D || (u16)(code - 0x61) < 0x24 || (u16)(code - 0x85) < 2) {
        record->flags |= 1;
    }
    record->state = 1;
    D_80220E08 = 0;
    i = D_80220DB0 - 1;
    if (i != D_80220DB0) {
        s32 stop = D_80220DB0;
        ResultRecord *base = (ResultRecord *)D_80220DB8;
        walk = base + i;
        do {
            if (walk->state != 0 && (walk->flags & 1)) {
                D_80220E08 = walk;
                return;
            }
            i--;
            walk--;
            if (i < 0) {
                walk = base + 3;
                i = 3;
            }
        } while (i != stop);
    }
}
