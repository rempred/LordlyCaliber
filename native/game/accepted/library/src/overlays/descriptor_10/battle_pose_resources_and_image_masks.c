/*
 * Manage CombatPosePoolRecord entries for battle sprites.
 * Resolve body and equipment variants, read pose bounds and compose
 * masked images from the selected parts.
 */
#include "common/bcopy.h"
#include "game/combat_pose_lookup.h"
#include "game/combat_pose_pool.h"
#include "game/combat_pose_record.h"
#include "game/combat_draw.h"

typedef struct CombatPoseBounds {
    int low04;
    int low08;
    int high04;
    int high08;
} CombatPoseBounds;

typedef struct CombatImage { u8 field_00, field_01, field_02, field_03; u16 width, height; } CombatImage;

static const CombatPoseBounds D_801D03A0 = { 1000, 1000, -1000, -1000 };

u8 D_801CEEC0[][4] = {
    { 0, 0, 1, 1 }, { 0, 0, 1, 0 }, { 1, 1, 0, 0 }, { 1, 1, 1, 0 },
    { 1, 1, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 },
};
u8 D_801CEEE0[] = {
    1, 3, 3, 2, 2, 2, 1, 1, 1, 1, 1, 1,
    4, 3, 3, 2, 3, 3, 3, 3, 3, 4, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
};
u8 D_801CEF00 = 0;
static u32 s_801CEF04[3] = { 0 };

CombatPosePoolRecord *D_801D0728;

extern int func_002015C8(int, int, int, int);
extern int battle_art_get_body_variant(int, int, int, int);
extern int equipment_get_element(int);
extern u32 resource_read_header_size(u32);
extern void *resource_alloc_tree_scan(u32);
extern void *resource_dma_read(void *, unsigned int);
extern void *resource_load_decompressed(u32);
extern void *func_0002e348(u32);
extern void *func_00204A70(void *, u32, u16 *, u8 *, u32);
extern void *func_002043E0(void *, u32, u16 *, u8 *, u32);
extern u32 func_00201E38(int, u32);
extern float __builtin_sqrtf(float);

static void func_0020626C(int handle, int *fieldA8, int *fieldAA,
                  int *fieldAC, int *fieldAE);
static u32 *func_002060EC(int handle);

void func_00205220(void)
{
}

void func_00205228(void)
{
}

int func_00205230(int handle, int directoryIndex)
{
    CombatPoseScratch scratch;
    int low = 1000;
    int high = -1000;
    int index = 0;

    while (func_00205608(handle, directoryIndex, index, &scratch.record)) {
        if (scratch.record.field_08 < low)
            low = scratch.record.field_08;
        if (high < scratch.record.field_08 + scratch.record.field_10)
            high = scratch.record.field_08 + scratch.record.field_10;
        index++;
    }
    if (high - low < 0)
        return 0;
    return high - low;
}

int func_002052D4(int handle, int directoryIndex)
{
    CombatPoseScratch scratch;
    int low = 1000;
    int high = -1000;
    int index = 0;

    while (func_00205608(handle, directoryIndex, index, &scratch.record)) {
        if (scratch.record.field_04 < low)
            low = scratch.record.field_04;
        if (high < scratch.record.field_04 + scratch.record.field_0C)
            high = scratch.record.field_04 + scratch.record.field_0C;
        index++;
    }
    if (high - low < 0)
        return 0;
    return high - low;
}

CombatPoseBounds func_00205378(int handle, int directoryIndex)
{
    CombatPoseScratch scratch;
    CombatPoseBounds bounds = D_801D03A0;
    int index = 0;

    while (func_00205608(handle, directoryIndex, index, &scratch.record)) {
        if (scratch.record.field_04 < bounds.low04)
            bounds.low04 = scratch.record.field_04;
        if (scratch.record.field_08 < bounds.low08)
            bounds.low08 = scratch.record.field_08;
        if (bounds.high04 < scratch.record.field_04 + scratch.record.field_0C)
            bounds.high04 = scratch.record.field_04 + scratch.record.field_0C;
        if (bounds.high08 < scratch.record.field_08 + scratch.record.field_10)
            bounds.high08 = scratch.record.field_08 + scratch.record.field_10;
        index++;
    }
    return bounds;
}

int func_00205484(int key, int variant_key, int selector_c, int selector_d, int directoryIndex,
                  u32 selected, CombatPoseIndexedRecord *out)
{
    int firstIndex, firstReplacement, secondIndex, secondReplacement;
    int handle = func_002015C8(key, variant_key, selector_c, selector_d);
    u32 *directory;
    u16 *record;
    int result;

    func_0020626C(handle, &firstIndex, &firstReplacement,
                  &secondIndex, &secondReplacement);
    if (directoryIndex == firstIndex) {
        directoryIndex = firstReplacement;
        out->record.field_14 = 0x40;
    } else if (directoryIndex == secondIndex) {
        directoryIndex = secondReplacement;
        out->record.field_14 = 0x80;
    } else {
        out->record.field_14 = 0;
    }

    directory = func_002060EC(handle);
    if (directory != 0)
        record = (u16 *)((u32)directory + directory[directoryIndex]);
    else
        record = 0;

    if (selected >= *record++) {
        result = 0;
    } else {
        record += selected * 8;
        out->index = selected;
        out->record.field_00 = record[0];
        out->record.field_04 = (short)record[1];
        out->record.field_08 = (short)record[2];
        out->record.field_0C = record[3];
        out->record.field_10 = record[4];
        out->record.field_14 |= record[5];
        out->record.field_18 = (float)(record[6] >> 10) +
                              (float)(record[6] & 0x3FF) / 1024.0f;
        out->record.field_1C = (float)(record[7] >> 10) +
                              (float)(record[7] & 0x3FF) / 1024.0f;
        result = 1;
    }
    return result;
}

int func_00205608(int handle, int directoryIndex, u32 selected,
                  CombatPoseRecord *out)
{
    u32 *directory = func_002060EC(handle);
    u16 *record;
    int result;

    if (directory != 0) {
        record = (u16 *)((u32)directory + directory[directoryIndex]);
    } else {
        record = 0;
    }
    if (selected >= *record++) {
        result = 0;
    } else {
        record += selected * 8;
        out->field_00 = record[0];
        out->field_04 = (short)record[1];
        out->field_08 = (short)record[2];
        out->field_0C = record[3];
        out->field_10 = record[4];
        out->field_14 = record[5];
        out->field_18 = (float)(record[6] >> 10)
                     + (float)(record[6] & 0x3FF) / 1024.0f;
        out->field_1C = (float)(record[7] >> 10)
                     + (float)(record[7] & 0x3FF) / 1024.0f;
        result = 1;
    }
    return result;
}

int func_00205720(unsigned int value)
{
    return (value >> 24) | ((value >> 8) & 0xFF00) | ((value & 0xFF00) << 8) | (value << 24);
}

int func_00205748(int value)
{
    return ((unsigned int)(value & 0xFF00) >> 8) | ((value & 0xFF) << 8);
}

void func_00205760(int mask)
{
    D_801CEF00 |= mask;
}

void func_00205778(int mask)
{
    D_801CEF00 &= ~mask;
}

unsigned char func_00205794(void)
{
    return D_801CEF00;
}

void func_002057A0(void)
{
    D_801CEF00 = 2;
    D_801D0728 = resource_alloc(0xDC0);
    bzero(D_801D0728, 0xDC0);
}

void func_002057DC(void)
{
    u32 i, j;

    if (D_801D0728 != 0) {
        for (i = 0; i < 20; i++) {
            for (j = 0; j < D_801D0728[i].field_18; j++) {
                if (D_801D0728[i].field_38[j] != 0)
                    resource_free(D_801D0728[i].field_38[j]);
                if (D_801D0728[i].field_3C[j] != 0)
                    resource_free(D_801D0728[i].field_3C[j]);
                if (D_801D0728[i].field_40[j] != 0)
                    resource_free(D_801D0728[i].field_40[j]);
            }
            for (j = 0; j < 10; j++) {
                if (D_801D0728[i].field_70[j] != 0)
                    resource_free(D_801D0728[i].field_70[j]);
            }
            resource_free(D_801D0728[i].field_08);
            resource_free(D_801D0728[i].field_48);
            resource_free(D_801D0728[i].field_44);
            resource_free(D_801D0728[i].field_6C);
            resource_free(D_801D0728[i].field_2C);
        }
        resource_free(D_801D0728);
        D_801D0728 = 0;
    }
}

void func_00205988(int handle, int field0C)
{
    u32 i, j;

    if (D_801D0728 != 0) {
        for (i = 0; i < 20; i++) {
            if (D_801D0728[i].field_00 == handle &&
                D_801D0728[i].field_0C == field0C) {
                for (j = 0; j < D_801D0728[i].field_18; j++)
                    resource_free(D_801D0728[i].field_38[j]);
                for (j = 0; j < D_801D0728[i].field_18; j++)
                    resource_free(D_801D0728[i].field_3C[j]);
                for (j = 0; j < D_801D0728[i].field_18; j++)
                    resource_free(D_801D0728[i].field_40[j]);
                for (j = 0; j < 10; j++)
                    resource_free(D_801D0728[i].field_70[j]);
                resource_free(D_801D0728[i].field_08);
                resource_free(D_801D0728[i].field_48);
                resource_free(D_801D0728[i].field_44);
                resource_free(D_801D0728[i].field_6C);
                resource_free(D_801D0728[i].field_2C);
                bzero(&D_801D0728[i], 0xB0);
            }
        }
    }
}

#define RECORD_BYTES(token) D_801CEEE0[(token)]

void func_00205BA0(CombatPosePoolRecord *record)
{
    u32 *directory = record->field_44;
    u8 *cursor = (u8 *)directory + directory[0x98 / 4];
    u32 count = *cursor++;
    u32 index;

    record->field_AC = 0xFFFF;
    record->field_AE = 0xFFFF;
    record->field_A8 = 0xFFFF;
    record->field_AA = 0xFFFF;
    for (index = 0; index < count; index++) {
        if (*cursor == 1) {
            record->field_AA = record->field_A8;
            record->field_A8 = cursor[1];
        }
        cursor += RECORD_BYTES(*cursor);
    }
    if (record->field_4C >= 0x58) {
        cursor = (u8 *)directory + directory[0x160 / 4];
        count = *cursor++;
        for (index = 0; index < count; index++) {
            if (*cursor == 1) {
                record->field_AE = record->field_AC;
                record->field_AC = cursor[1];
            }
            cursor += RECORD_BYTES(*cursor);
        }
    }
}

static CombatPosePoolRecord *func_00205C88(CombatPosePoolRecord *record,
                                 int key, int variant_key, int selector_c, int selector_d, int variant)
{
    u32 *offsets;
    u32 *decoded;
    /* Keep this allocation count separate from the parser count below:
     * sharing the local changes KMC's saved-register allocation.
     */
    u32 entryCount, wordBytes, byteBytes, totalBytes;
    u32 position;
    u32 *directory;
    u8 *cursor;
    u32 index, count;

    switch (key) {
    case 0x3B: variant = 11; break;
    case 0x3C: variant = 13; break;
    case 0x3D: variant = 15; break;
    case 0x3E: variant = 18; break;
    case 0x39:
    case 0x3F:
    case 0x40: variant = 2; break;
    case 0x41: variant = 3; break;
    case 0x42: variant = 4; break;
    case 0x43: variant = 5; break;
    case 0x44: variant = 6; break;
    case 0x3A:
    case 0x46: variant = 8; break;
    }

    record->field_00 = func_002015C8(key, variant_key, selector_c, selector_d);
    if (record->field_00 == 0)
        return 0;
    offsets = resource_alloc_tree_scan(resource_read_header_size(0x003B6CD0));
    resource_dma_read(offsets, 0x003B6CD0);
    record->field_04 = offsets[record->field_00 - 1];
    record->field_08 = resource_alloc(resource_read_header_size(record->field_04));
    if (record->field_08 == 0) {
        resource_free(offsets);
        return 0;
    }
    resource_dma_read(record->field_08, record->field_04);
    resource_free(offsets);
    record->field_48 = resource_load_decompressed(record->field_08[0]);
    record->field_44 = resource_load_decompressed(record->field_08[1]);
    decoded = func_0002e348(record->field_08[2]);
    record->field_6C = resource_load_decompressed(record->field_08[3]);
    record->field_50 = record->field_48[0] >> 2;
    record->field_4C = record->field_44[0] >> 2;
    record->field_0C = battle_art_get_body_variant(key, variant_key, selector_c, selector_d);
    record->field_10 = (u8)battle_art_get_equipment_variant((u16)variant);
    record->field_14 = (u8)equipment_get_element((u16)variant);
    record->field_1C = decoded[0];
    record->field_18 = decoded[0] + 10;
    record->field_20 = decoded[1];
    entryCount = record->field_18;
    record->field_24 = decoded[2];
    record->field_28 = decoded[3];
    record->field_A2[0] = ((u8 *)decoded)[0x10];
    record->field_A2[1] = ((u8 *)decoded)[0x11];
    record->field_A2[2] = ((u8 *)decoded)[0x12];
    record->field_A2[3] = ((u8 *)decoded)[0x13];
    record->field_A2[4] = ((u8 *)decoded)[0x14];
    record->field_A2[5] = ((u8 *)decoded)[0x15];
    byteBytes = (entryCount + 7) & ~7;
    wordBytes = (entryCount * 4 + 7) & ~7;
    totalBytes = wordBytes + byteBytes + byteBytes + byteBytes + byteBytes +
                 wordBytes + byteBytes + wordBytes + byteBytes;
    record->field_2C = resource_alloc(totalBytes);
    record->field_30 = record->field_2C + totalBytes;
    position = (u32)record->field_2C;
    record->field_38 = (void **)position;
    position += wordBytes;
    record->field_54 = (u8 *)position;
    position += byteBytes;
    record->field_58 = (u8 *)position;
    position += byteBytes;
    record->field_5C = (u8 *)position;
    position += byteBytes;
    record->field_60 = (u8 *)position;
    position += byteBytes;
    record->field_3C = (void **)position;
    position += wordBytes;
    record->field_64 = (u8 *)position;
    position += byteBytes;
    record->field_40 = (void **)position;
    position += wordBytes;
    record->field_68 = (u8 *)position;
    bzero(record->field_38, wordBytes);
    bzero(record->field_3C, wordBytes);
    bzero(record->field_40, wordBytes);
    bzero(record->field_58, byteBytes);
    bzero(record->field_60, byteBytes);
    bzero(record->field_64, byteBytes);
    bzero(record->field_68, byteBytes);
    bcopy((u8 *)decoded + 0x20, record->field_54, record->field_1C);
    bcopy((u8 *)decoded + decoded[7], record->field_5C, record->field_1C);

    directory = record->field_44;
    cursor = (u8 *)directory + directory[0x98 / 4];
    count = *cursor++;
    record->field_AC = 0xFFFF;
    record->field_AE = 0xFFFF;
    record->field_A8 = 0xFFFF;
    record->field_AA = 0xFFFF;
    for (index = 0; index < count; index++) {
        if (*cursor == 1) {
            record->field_AA = record->field_A8;
            record->field_A8 = cursor[1];
        }
        cursor += RECORD_BYTES(*cursor);
    }
    if (record->field_4C >= 0x58) {
        cursor = (u8 *)directory + directory[0x160 / 4];
        count = *cursor++;
        for (index = 0; index < count; index++) {
            if (*cursor == 1) {
                record->field_AE = record->field_AC;
                record->field_AC = cursor[1];
            }
            cursor += RECORD_BYTES(*cursor);
        }
    }
    resource_free(decoded);
    return record;
}

static u32 *func_002060EC(int handle)
{
    CombatPosePoolRecord *record = D_801D0728;
    int remaining = 19;
    int repeat;

    do {
        if (record->field_00 && record->field_00 == handle)
            return record->field_48;
        record++;
        /* Keep the old count explicit. A postfix loop condition makes KMC
         * compare the decremented count with -1 and reschedule this loop.
         */
        repeat = remaining;
        remaining--;
    } while (repeat);
    return 0;
}

u32 func_00206130(int handle)
{
    CombatPosePoolRecord *record = D_801D0728;
    int remaining = 19;
    int repeat;

    do {
        if (record->field_00 && record->field_00 == handle)
            return record->field_50;
        record++;
        /* Preserve KMC's old-count test and branch-delay decrement. */
        repeat = remaining;
        remaining--;
    } while (repeat);
    return 0;
}

u32 *func_00206174(int handle)
{
    CombatPosePoolRecord *record = D_801D0728;
    int remaining = 19;
    int repeat;

    do {
        if (record->field_00 && record->field_00 == handle)
            return record->field_44;
        record++;
        /* Preserve KMC's old-count test and branch-delay decrement. */
        repeat = remaining;
        remaining--;
    } while (repeat);
    return 0;
}

u32 func_002061B8(int handle)
{
    CombatPosePoolRecord *record = D_801D0728;
    int remaining = 19;
    int repeat;

    do {
        if (record->field_00 && record->field_00 == handle)
            return record->field_4C;
        record++;
        /* Preserve KMC's old-count test and branch-delay decrement. */
        repeat = remaining;
        remaining--;
    } while (repeat);
    return 0;
}

void func_002061FC(int handle, u32 *replacement)
{
    CombatPosePoolRecord *record = D_801D0728;
    int remaining = 19;
    int repeat;

    do {
        if (record->field_00 && record->field_00 == handle) {
            resource_free(record->field_44);
            record->field_44 = replacement;
            return;
        }
        record++;
        /* Preserve KMC's old-count test and branch-delay decrement. */
        repeat = remaining;
        remaining--;
    } while (repeat);
}

static void func_0020626C(int handle, int *fieldA8, int *fieldAA,
                  int *fieldAC, int *fieldAE)
{
    CombatPosePoolRecord *record = D_801D0728;
    int remaining = 19;
    int repeat;

    do {
        if (record->field_00 && record->field_00 == handle) {
            *fieldA8 = record->field_A8;
            *fieldAA = record->field_AA;
            *fieldAC = record->field_AC;
            *fieldAE = record->field_AE;
            return;
        }
        record++;
        /* Preserve KMC's old-count test and branch-delay decrement. */
        repeat = remaining;
        remaining--;
    } while (repeat);
}

void func_002062D0(int handle, u8 *out)
{
    CombatPosePoolRecord *record = D_801D0728;
    int remaining = 19;
    int repeat;

    do {
        if (record->field_00 && record->field_00 == handle) {
            out[0] = record->field_A2[0];
            out[1] = record->field_A2[1];
            out[2] = record->field_A2[2];
            out[3] = record->field_A2[3];
            out[4] = record->field_A2[4];
            out[5] = record->field_A2[5];
            return;
        }
        record++;
        /* Preserve KMC's old-count test and branch-delay decrement. */
        repeat = remaining;
        remaining--;
    } while (repeat);
}

void *func_00206340(int key, int variant_key, CombatPoseIndexedRecord *request,
                    int selector_d, int selector_c, int variant, u8 *valueOut)
{
    CombatPosePoolRecord *record;
    u32 selected = 0;
    u32 previous = 0;
    u8 *decoded;
    u32 flags = D_801CEF00;
    u32 i, index, originalIndex;
    int handle, resolvedVariant;
    u8 kind;
    u16 *table;
    void *result;

    switch (key) {
    case 0x3B: resolvedVariant = 11; break;
    case 0x3C: resolvedVariant = 13; break;
    case 0x3D: resolvedVariant = 15; break;
    case 0x3E: resolvedVariant = 18; break;
    case 0x39:
    case 0x3F:
    case 0x40: resolvedVariant = 2; break;
    case 0x41: resolvedVariant = 3; break;
    case 0x42: resolvedVariant = 4; break;
    case 0x43: resolvedVariant = 5; break;
    case 0x44: resolvedVariant = 6; break;
    case 0x3A:
    case 0x46: resolvedVariant = 8; break;
    default: resolvedVariant = variant; break;
    }

    /* A separate switch result keeps the parameter in its argument home. */
    variant = resolvedVariant;
    handle = func_002015C8(key, variant_key, selector_c, selector_d);
    for (i = 0; i < 20; i++) {
        record = &D_801D0728[i];
        if (record->field_00 != handle)
            continue;
        index = request->record.field_00;
        kind = record->field_54[index];
        originalIndex = index;
        if (request->record.field_14 & 0xC0) {
            flags |= 4;
            if (request->record.field_14 & 0x40)
                index = record->field_1C + request->index;
            else
                index = record->field_1C + request->index + 5;
        }
        if ((key == 0x39 || key == 0x3F) && kind == 2)
            kind = 1;
        if (kind < 2) {
            switch (kind) {
            case 0:
                selected = battle_art_get_body_variant(key, variant_key, selector_c, selector_d);
                previous = record->field_0C;
                break;
            case 1:
                selected = (u8)battle_art_get_equipment_variant((u16)variant);
                previous = record->field_10;
                break;
            }
            if (previous != selected)
                continue;
            if (valueOut)
                *valueOut = record->field_58[originalIndex];
            if (flags & 1) {
                if (record->field_40[index]) {
                    record->field_68[index] = 15;
                    return record->field_40[index];
                }
            } else {
                if (record->field_38[index]) {
                    record->field_60[index] = 15;
                    return record->field_38[index];
                }
                if (record->field_3C[index]) {
                    record->field_64[index] = 15;
                    return record->field_3C[index];
                }
            }
            decoded = func_0002e348(record->field_08[originalIndex + 4]);
            table = (u16 *)record->field_6C + (record->field_5C[originalIndex] << 8);
            if (flags & 2) {
                result = func_00204A70(decoded, selected < decoded[2] ? selected : 0,
                                      table, &record->field_58[originalIndex], (u8)flags);
                if (flags & 1) {
                    record->field_40[index] = result;
                    record->field_68[index] = 15;
                } else {
                    record->field_38[index] = result;
                    record->field_60[index] = 15;
                }
            } else {
                result = func_002043E0(decoded, selected < decoded[2] ? selected : 0,
                                      table, &record->field_58[originalIndex], (u8)flags);
                record->field_3C[index] = result;
                record->field_64[index] = 15;
            }
        } else {
            selected = (u8)equipment_get_element((u16)variant);
            previous = record->field_14;
            if (previous != selected)
                continue;
            if (valueOut)
                *valueOut = record->field_58[originalIndex];
            if (flags & 1) {
                if (record->field_40[index]) {
                    record->field_68[index] = 15;
                    return record->field_40[index];
                }
            } else {
                if (record->field_38[index]) {
                    record->field_60[index] = 15;
                    return record->field_38[index];
                }
                if (record->field_3C[index]) {
                    record->field_64[index] = 15;
                    return record->field_3C[index];
                }
            }
            decoded = resource_load_decompressed(record->field_08[originalIndex + 4]);
            table = (u16 *)record->field_6C +
                    ((record->field_5C[originalIndex] << 8) + (selected << 4));
            if (flags & 2) {
                result = func_00204A70(decoded, 0, table,
                                      &record->field_58[originalIndex], (u8)flags);
                if (flags & 1) {
                    record->field_40[index] = result;
                    record->field_68[index] = 15;
                } else {
                    record->field_38[index] = result;
                    record->field_60[index] = 15;
                }
            } else {
                result = func_002043E0(decoded, 0, table,
                                      &record->field_58[originalIndex], (u8)flags);
                record->field_3C[index] = result;
                record->field_64[index] = 15;
            }
        }
        resource_free(decoded);
        return result;
    }
    return 0;
}

#define RESOLVE_SLOT(slot, counter, convert) \
    if (record->slot[index] == 0) { \
        decoded = resource_load_decompressed(record->field_08[originalIndex + 4]); \
        if (*(u16 *)decoded == 0x5554) { \
            record->slot[index] = convert(decoded, \
                selected < decoded[2] ? selected : 0, \
                (u16 *)record->field_6C + (record->field_5C[originalIndex] << 8), \
                &record->field_58[originalIndex], (u8)flags); \
            resource_free(decoded); \
        } else if (*(u16 *)decoded == 0x3634) { \
            record->slot[index] = decoded; \
        } \
    } \
    record->counter[index] = 15; \
    return record->slot[index]

void *func_00206888(int handle, CombatPoseIndexedRecord *request,
                    u32 selected, u8 *valueOut)
{
    u32 flags = D_801CEF00;
    CombatPosePoolRecord *record;
    u32 i, index, originalIndex;
    u8 *decoded;

    for (i = 0; i < 20; i++) {
        record = &D_801D0728[i];
        if (record->field_00 != handle || record->field_0C != selected)
            continue;
        index = request->record.field_00;
        originalIndex = index;
        if (request->record.field_14 & 0xC0) {
            flags |= 4;
            if (request->record.field_14 & 0x40)
                index = record->field_1C + request->index;
            else
                index = record->field_1C + request->index + 5;
        }
        if (valueOut)
            *valueOut = record->field_58[originalIndex];
        if (flags & 2) {
            if (flags & 1) {
                RESOLVE_SLOT(field_40, field_68, func_00204A70);
            } else {
                RESOLVE_SLOT(field_38, field_60, func_00204A70);
            }
        } else {
            RESOLVE_SLOT(field_3C, field_64, func_002043E0);
        }
    }
    return 0;
}

#undef RESOLVE_SLOT

#define RESOLVE_SLOT(slot, counter, convert, argument, tableOffset) \
    if (record->slot[index] == 0) { \
        decoded = resource_load_decompressed(record->field_08[originalIndex + 4]); \
        record->slot[index] = convert(decoded, argument, \
            (u16 *)record->field_6C + (tableOffset), \
            &record->field_58[originalIndex], (u8)flags); \
        resource_free(decoded); \
    } \
    record->counter[index] = 15; \
    return record->slot[index]

void *func_00206BE0(int key, int variant_key, CombatPoseIndexedRecord *request,
                    int selector_d, int selector_c, int variant, u8 *valueOut)
{
    CombatPosePoolRecord *record;
    u32 selected = 0;
    u32 previous = 0;
    u8 *decoded;
    u32 flags = D_801CEF00;
    u32 i, index, originalIndex;
    int handle, resolvedVariant;
    u8 kind;

    switch (key) {
    case 0x3B: resolvedVariant = 11; break;
    case 0x3C: resolvedVariant = 13; break;
    case 0x3D: resolvedVariant = 15; break;
    case 0x3E: resolvedVariant = 18; break;
    case 0x39:
    case 0x3F:
    case 0x40: resolvedVariant = 2; break;
    case 0x41: resolvedVariant = 3; break;
    case 0x42: resolvedVariant = 4; break;
    case 0x43: resolvedVariant = 5; break;
    case 0x44: resolvedVariant = 6; break;
    case 0x3A:
    case 0x46: resolvedVariant = 8; break;
    default: resolvedVariant = variant; break;
    }
    variant = resolvedVariant;
    handle = func_002015C8(key, variant_key, selector_c, selector_d);
    for (i = 0; i < 20; i++) {
        record = &D_801D0728[i];
        if (record->field_00 != handle)
            continue;
        index = request->record.field_00;
        kind = record->field_54[index];
        originalIndex = index;
        if (request->record.field_14 & 0xC0) {
            flags |= 4;
            if (request->record.field_14 & 0x40)
                index = record->field_1C + request->index;
            else
                index = record->field_1C + request->index + 5;
        }
        if ((key == 0x39 || key == 0x3F) && kind == 2)
            kind = 1;
        if (kind < 2) {
            switch (kind) {
            case 0:
                selected = battle_art_get_body_variant(key, variant_key, selector_c, selector_d);
                previous = record->field_0C;
                break;
            case 1:
                selected = (u8)battle_art_get_equipment_variant((u16)variant);
                previous = record->field_10;
                break;
            }
            if (previous != selected)
                continue;
            if (valueOut)
                *valueOut = record->field_58[originalIndex];
            if (flags & 2) {
                if (flags & 1) {
                    RESOLVE_SLOT(field_40, field_68, func_00204A70,
                        selected < decoded[2] ? selected : 0,
                        record->field_5C[originalIndex] << 8);
                } else {
                    RESOLVE_SLOT(field_38, field_60, func_00204A70,
                        selected < decoded[2] ? selected : 0,
                        record->field_5C[originalIndex] << 8);
                }
            } else {
                RESOLVE_SLOT(field_3C, field_64, func_002043E0,
                    selected < decoded[2] ? selected : 0,
                    record->field_5C[originalIndex] << 8);
            }
        } else {
            selected = (u8)equipment_get_element((u16)variant);
            previous = record->field_14;
            if (previous != selected)
                continue;
            if (valueOut)
                *valueOut = record->field_58[originalIndex];
            if (flags & 2) {
                if (flags & 1) {
                    RESOLVE_SLOT(field_40, field_68, func_00204A70, 0,
                        (record->field_5C[originalIndex] << 8) + (selected << 4));
                } else {
                    RESOLVE_SLOT(field_38, field_60, func_00204A70, 0,
                        (record->field_5C[originalIndex] << 8) + (selected << 4));
                }
            } else {
                RESOLVE_SLOT(field_3C, field_64, func_002043E0, 0,
                    (record->field_5C[originalIndex] << 8) + (selected << 4));
            }
        }
    }
    return 0;
}

#undef RESOLVE_SLOT

void func_002071F4(void)
{
    u32 slot;
    u32 i;
    CombatPosePoolRecord *record;

    if (D_801D0728 != 0) {
        for (slot = 0; slot < 20; slot++) {
            record = &D_801D0728[slot];
            if (record->field_00 != 0) {
                for (i = 0; i < record->field_18; i++) {
                    if (record->field_38[i] != 0 && --record->field_60[i] == 0) {
                        resource_free(record->field_38[i]);
                        record->field_38[i] = 0;
                    }
                    if (record->field_3C[i] != 0 && --record->field_64[i] == 0) {
                        resource_free(record->field_3C[i]);
                        record->field_3C[i] = 0;
                    }
                    if (record->field_40[i] != 0 && --record->field_68[i] == 0) {
                        resource_free(record->field_40[i]);
                        record->field_40[i] = 0;
                    }
                }
                for (i = 0; i < 10; i++) {
                    /* The ten counters occupy bytes 0x98..0xA1 of the record. */
                    if (record->field_70[i] != 0 && --((u8 *)record + i)[0x98] == 0) {
                        resource_free(record->field_70[i]);
                        record->field_70[i] = 0;
                    }
                }
            }
        }
    }
}

void func_002073CC(int key, int value)
{
    CombatPosePoolRecord *scan = D_801D0728;
    CombatPosePoolRecord *record;
    u32 i, old;
    u32 *offsets;
    u32 *decoded;
    u32 count, byteBytes, wordBytes;
    /* Separate publication temporaries preserve KMC's argument scheduling. */
    u8 *cursor, *p54, *p58, *p5C, *p60, *p3C, *p64, *p40, *p68;

    for (i = 0; i < 20; i++, scan++) {
        if (scan->field_00 == key && scan->field_0C == value)
            return;
    }
    record = D_801D0728;
    /* Keep the old counter across the pointer advance. The explicit exit
     * prevents KMC from rotating and duplicating the first field test.
     */
    i = 19;
    do {
        if (record->field_00 == 0)
            goto initialize;
        old = i;
        record++;
        i--;
    } while (old != 0);
initialize:

    record->field_00 = key;
    offsets = resource_alloc_tree_scan(resource_read_header_size(0x003B6CD0));
    resource_dma_read(offsets, 0x003B6CD0);
    record->field_04 = offsets[key - 1];
    record->field_08 = resource_alloc(resource_read_header_size(record->field_04));
    resource_dma_read(record->field_08, record->field_04);
    resource_free(offsets);
    record->field_48 = resource_load_decompressed(record->field_08[0]);
    record->field_44 = resource_load_decompressed(record->field_08[1]);
    decoded = func_0002e348(record->field_08[2]);
    record->field_6C = resource_load_decompressed(record->field_08[3]);
    record->field_50 = record->field_48[0] >> 2;
    record->field_4C = record->field_44[0] >> 2;
    record->field_0C = value;
    record->field_10 = value;
    record->field_14 = value;
    record->field_18 = decoded[0];
    record->field_20 = decoded[1];
    count = record->field_18;
    record->field_24 = decoded[2];
    record->field_28 = decoded[3];
    byteBytes = (count + 7) & ~7;
    wordBytes = (count * 4 + 7) & ~7;
    cursor = resource_alloc(wordBytes + byteBytes + byteBytes + byteBytes +
                          byteBytes + wordBytes + byteBytes + wordBytes + byteBytes);
    record->field_38 = (void **)cursor;
    record->field_2C = cursor;
    p54 = cursor + wordBytes;
    record->field_54 = p54;
    p58 = p54 + byteBytes;
    record->field_58 = p58;
    p5C = p58 + byteBytes;
    record->field_5C = p5C;
    p60 = p5C + byteBytes;
    record->field_60 = p60;
    p3C = p60 + byteBytes;
    record->field_3C = (void **)p3C;
    p64 = p3C + wordBytes;
    record->field_64 = p64;
    p40 = p64 + byteBytes;
    record->field_40 = (void **)p40;
    p68 = p40 + wordBytes;
    record->field_68 = p68;
    bzero(record->field_38, wordBytes);
    bzero(record->field_3C, wordBytes);
    bzero(record->field_40, wordBytes);
    bzero(record->field_58, byteBytes);
    bzero(record->field_60, byteBytes);
    bzero(record->field_64, byteBytes);
    bzero(record->field_68, byteBytes);
    bcopy(decoded + 8, record->field_54, record->field_18);
    bcopy((u8 *)decoded + decoded[7], record->field_5C, record->field_18);
    resource_free(decoded);
}

static __inline__ int resolve_variant(int a, int variant)
{
    switch (a) {
    case 0x3B: return 11;
    case 0x3C: return 13;
    case 0x3D: return 15;
    case 0x3E: return 18;
    case 0x39:
    case 0x3F:
    case 0x40: return 2;
    case 0x41: return 3;
    case 0x42: return 4;
    case 0x43: return 5;
    case 0x44: return 6;
    case 0x3A:
    case 0x46: return 8;
    }
    return variant;
}

static __inline__ CombatPosePoolRecord *find_0C(int key, int variant_key, int selector_c, int selector_d)
{
    int handle = func_002015C8(key, variant_key, selector_c, selector_d);
    int selected = battle_art_get_body_variant(key, variant_key, selector_c, selector_d);
    CombatPosePoolRecord *record;
    u32 i;
    for (i = 0, record = D_801D0728; i < 20; i++, record++) {
        if (record->field_00 == handle && record->field_0C == selected)
            return record;
    }
    return 0;
}

#define DEFINE_VARIANT_LOOKUP(name, field, map) \
static __inline__ CombatPosePoolRecord *name(int key, int variant_key, int selector_c, int selector_d, int variant) \
{ \
    int handle; \
    u32 selected, i; \
    CombatPosePoolRecord *record; \
    variant = resolve_variant(key, variant); \
    handle = func_002015C8(key, variant_key, selector_c, selector_d); \
    selected = (u8)map((u16)variant); \
    for (i = 0, record = D_801D0728; i < 20; i++, record++) { \
        if (record->field_00 == handle && record->field == selected) \
            return record; \
    } \
    return 0; \
}
DEFINE_VARIANT_LOOKUP(find_10, field_10, battle_art_get_equipment_variant)
DEFINE_VARIANT_LOOKUP(find_14, field_14, equipment_get_element)

void func_00207658(int *key, int *variant_key, int *selector_d, int *selector_c, int *variants, u32 count)
{
    CombatPosePoolRecord *found[3][10];
    u32 i;
    CombatPosePoolRecord *record;
    int remaining, repeat;

    for (i = 0; i < count; i++) {
        variants[i] = resolve_variant(key[i], variants[i]);
        found[0][i] = find_0C(key[i], variant_key[i], selector_c[i], selector_d[i]);
        found[1][i] = find_10(key[i], variant_key[i], selector_c[i], selector_d[i], variants[i]);
        found[2][i] = find_14(key[i], variant_key[i], selector_c[i], selector_d[i], variants[i]);
        if (found[0][i] == 0 || found[1][i] == 0 || found[2][i] == 0) {
            /* Keep the old countdown value: the retail scan tests it before
             * decrementing. The shared exit prevents KMC from peeling the scan. */
            record = D_801D0728;
            remaining = 19;
            do {
                if (record->field_00 == 0)
                    goto found_slot;
                record++;
                repeat = remaining;
                remaining--;
            } while (repeat);
found_slot:
            /* Retail waits here if all twenty records were occupied. */
            do {
            } while (remaining < 0);
            record = func_00205C88(record, key[i], variant_key[i], selector_c[i], selector_d[i], variants[i]);
            if (found[0][i] == 0)
                found[0][i] = record;
            if (found[1][i] == 0)
                found[1][i] = record;
            if (found[2][i] == 0)
                found[2][i] = record;
        }
    }
}

#undef DEFINE_VARIANT_LOOKUP

void func_00207A70(void)
{
    int i;
    int slot;

    if (D_801D0728 != 0) {
        for (slot = 0; slot < 20; slot++) {
            for (i = 0; i < D_801D0728[slot].field_18; i++) {
                if (D_801D0728[slot].field_38[i] != 0) {
                    resource_free(D_801D0728[slot].field_38[i]);
                    D_801D0728[slot].field_38[i] = 0;
                }
                if (D_801D0728[slot].field_3C[i] != 0) {
                    resource_free(D_801D0728[slot].field_3C[i]);
                    D_801D0728[slot].field_3C[i] = 0;
                }
                if (D_801D0728[slot].field_40[i] != 0) {
                    resource_free(D_801D0728[slot].field_40[i]);
                    D_801D0728[slot].field_40[i] = 0;
                }
            }
            for (i = 0; i < 10; i++) {
                if (D_801D0728[slot].field_70[i] != 0) {
                    resource_free(D_801D0728[slot].field_70[i]);
                    D_801D0728[slot].field_70[i] = 0;
                }
            }
        }
    }
}

void func_00207C08(int key)
{
    int i;
    int slot;

    if (D_801D0728 != 0) {
        for (slot = 0; slot < 20; slot++) {
            if (D_801D0728[slot].field_00 == key) {
                for (i = 0; i < D_801D0728[slot].field_18; i++) {
                    if (D_801D0728[slot].field_38[i] != 0) {
                        resource_free(D_801D0728[slot].field_38[i]);
                        D_801D0728[slot].field_38[i] = 0;
                    }
                    if (D_801D0728[slot].field_3C[i] != 0) {
                        resource_free(D_801D0728[slot].field_3C[i]);
                        D_801D0728[slot].field_3C[i] = 0;
                    }
                    if (D_801D0728[slot].field_40[i] != 0) {
                        resource_free(D_801D0728[slot].field_40[i]);
                        D_801D0728[slot].field_40[i] = 0;
                    }
                }
                for (i = 0; i < 10; i++) {
                    if (D_801D0728[slot].field_70[i] != 0) {
                        resource_free(D_801D0728[slot].field_70[i]);
                        D_801D0728[slot].field_70[i] = 0;
                    }
                }
                resource_free(D_801D0728[slot].field_08);
                resource_free(D_801D0728[slot].field_48);
                resource_free(D_801D0728[slot].field_44);
                resource_free(D_801D0728[slot].field_6C);
                resource_free(D_801D0728[slot].field_2C);
                bzero(&D_801D0728[slot], 0xB0);
            }
        }
    }
}

#define BLEND_PIXEL(n) \
    ((u16 *)destinationRow)[n] = (((((u16 *)destinationRow)[n] & 0xF800) * (255 - (int)alpha) / 255 + \
                       (((u16 *)sourceRow)[n] & 0xF800) * (int)alpha / 255) & 0xF800) | \
                     (((((u16 *)destinationRow)[n] & 0x07C0) * (255 - (int)alpha) / 255 + \
                       (((u16 *)sourceRow)[n] & 0x07C0) * (int)alpha / 255) & 0x07C0) | \
                     (((((u16 *)destinationRow)[n] & 0x003E) * (255 - (int)alpha) / 255 + \
                       (((u16 *)sourceRow)[n] & 0x003E) * (int)alpha / 255) & 0x003E); \
    coverage = alphaRow[n] + (int)alpha; \
    if (coverage > 255) coverage = 255; \
    alphaRow[n] = coverage

void *func_00207E30(int key, int variant_key, int directoryIndex, int selector_d, int selector_c,
                   int variant, CombatPoseBounds *bounds)
{
    CombatPoseScratch scratch;
    CombatPoseBounds localBounds;
    int resolvedVariant, width, height, bytes, pixelBytes;
    CombatImage *input, *maskBase;
    u16 *sourceRow;
    u8 *maskRow, *destinationRow, *alphaRow;
    int stride, alphaStride, index;
    CombatImage *output, *outputMask;
    int handle;
    int maskStride;
    CombatImage *inputMask;
    int y, sourceStride;
    int x, dx, dy;
    u8 packed;
    int coverage;
    u32 alpha, expanded;

    switch (key) {
    case 0x3B: resolvedVariant = 11; break;
    case 0x3C: resolvedVariant = 13; break;
    case 0x3D: resolvedVariant = 15; break;
    case 0x3E: resolvedVariant = 18; break;
    case 0x39: case 0x3F: case 0x40: resolvedVariant = 2; break;
    case 0x41: resolvedVariant = 3; break;
    case 0x42: resolvedVariant = 4; break;
    case 0x43: resolvedVariant = 5; break;
    case 0x44: resolvedVariant = 6; break;
    case 0x3A: case 0x46: resolvedVariant = 8; break;
    default: resolvedVariant = variant; break;
    }
    variant = resolvedVariant;
    handle = func_002015C8(key, variant_key, selector_c, selector_d);
    localBounds = func_00205378(handle, directoryIndex);
    *bounds = localBounds;
    width = bounds->high04 - bounds->low04;
    height = bounds->high08 - bounds->low08;
    stride = func_00201E38(2, width);
    pixelBytes = stride * height;
    alphaStride = func_00201E38(1, width);
    bytes = alphaStride * height + pixelBytes + 16;
    index = 0;
    output = resource_alloc(bytes);
    outputMask = (CombatImage *)((u8 *)output + pixelBytes + 8);
    bzero(output, bytes);
    output->field_00 = outputMask->field_00 = 0x36;
    output->field_01 = outputMask->field_01 = 0x34;
    output->field_02 = 0;
    outputMask->field_02 = 4;
    output->field_03 = 2;
    outputMask->field_03 = 1;
    output->width = outputMask->width = width;
    output->height = outputMask->height = height;

    while (func_00205608(handle, directoryIndex, index, &scratch.indexed.record)) {
        input = func_00206340(key, variant_key, &scratch.indexed, selector_d, selector_c, variant, 0);
        sourceRow = (u16 *)(input + 1);
        maskBase = (CombatImage *)((u8 *)input +
                    func_00201E08(input->field_03, input->width, input->height));
        inputMask = maskBase + 1;
        sourceStride = func_00201E38(2, input->width);
        maskStride = func_00201E38(inputMask->field_03, inputMask->width);
        y = 0;
        dy = scratch.record.field_08 - bounds->low08;
        dx = scratch.record.field_04 - bounds->low04;
        destinationRow = (u8 *)(output + 1) +
            stride * dy + 2 * dx;
        alphaRow = (u8 *)(outputMask + 1) +
            alphaStride * dy + dx;
        maskRow = (u8 *)(maskBase + 2);
        while (y < input->height) {
            if (inputMask->field_03 == 1) {
                for (x = 0; x < input->width; x++) {
                    if (maskRow[x]) {
                        alphaRow[x] = maskRow[x];
                        /* Preserve the retail read/write even when the pixel is unchanged. */
                        ((u16 *)destinationRow)[x] = ((u16 *)destinationRow)[x];
                    }
                }
                /* Keep each format's four row updates together. KMC's later
                 * shared-tail merge retains the retail register allocation. */
                sourceRow = (u16 *)((u8 *)sourceRow + sourceStride);
                destinationRow += stride;
                maskRow += maskStride;
                alphaRow += alphaStride;
            } else {
                for (x = 0; x < input->width; x += 2) {
                    packed = *(volatile u8 *)(maskRow + x / 2);
                    coverage = (signed char)packed & 0xF0;
                    alpha = (u8)coverage;
                    if (alpha) {
                        alpha >>= 4;
                        expanded = coverage | alpha;
                        alpha = expanded;
                        BLEND_PIXEL(x);
                    }
                    coverage = packed & 0xF;
                    if (coverage) {
                        alpha = (u8)(coverage << 4);
                        alpha |= coverage;
                        BLEND_PIXEL(x + 1);
                    }
                }
                sourceRow = (u16 *)((u8 *)sourceRow + sourceStride);
                destinationRow += stride;
                maskRow += maskStride;
                alphaRow += alphaStride;
            }
            y++;
        }
        index++;
    }
    return output;
}

#undef BLEND_PIXEL

static void func_00208508(CombatImage *input, int parameter)
{
    CombatImage *inputMask;
    int stride, maskStride;
    u16 *source;
    u8 *sourceMask;
    int halfStride;
    CombatImage *output, *outputMask;
    int y, x, centerX, centerY, dx, dy;
    int sampleX, sampleY;
    u16 *destination;
    u8 *destinationMask;
    float scale, offsetX, offsetY, scaleDivisor;

    inputMask = (CombatImage *)((u8 *)input +
        (func_00201E08(input->field_03, input->width, input->height) + 8));
    stride = func_00201E38(input->field_03, input->width);
    maskStride = func_00201E38(inputMask->field_03, inputMask->width);
    /* Separate size lifetimes preserve KMC's allocation and copy registers. */
    {
        int bytes = maskStride * inputMask->height;
        bytes += 16;
        output = resource_alloc(stride * input->height + bytes);
    }
    {
        int bytes = maskStride * inputMask->height;
        bytes += 16;
        outputMask = (CombatImage *)((u8 *)output + (stride * input->height + 8));
        bzero(output, stride * input->height + bytes);
    }
    output->field_00 = outputMask->field_00 = 0x36;
    output->field_01 = outputMask->field_01 = 0x34;
    output->field_02 = 0;
    outputMask->field_02 = 4;
    output->field_03 = 2;
    outputMask->field_03 = 1;
    output->width = outputMask->width = input->width;
    output->height = outputMask->height = input->height;
    centerX = input->width >> 1;
    centerY = input->height >> 1;
    source = (u16 *)(input + 1);
    sourceMask = (u8 *)(inputMask + 1);
    for (y = 0; y < input->height; y++) {
        /* Keep the scale constant ahead of the signed half-stride calculation. */
        scaleDivisor = 100.0f;
        halfStride = stride / 2;
        destination = (u16 *)((u8 *)(output + 1) + y * stride);
        destinationMask = (u8 *)(outputMask + 1) + y * maskStride;
        for (x = 0; x < input->width; x++) {
            if (x == centerX && y == centerY) {
                dx = 1;
                dy = 1;
            } else {
                dx = x - centerX;
                dy = y - centerY;
            }
            /* The explicit builtin preserves KMC's inline sqrt and fallback call. */
            scale = (float)parameter + (float)(parameter * (input->width - parameter)) /
                __builtin_sqrtf((float)(dx * dx + dy * dy));
            /* The two axes cross in the original transform. */
            offsetX = (float)dy * scale / scaleDivisor;
            offsetY = (float)dx * scale / scaleDivisor;
            sampleX = (int)((float)x + offsetX);
            sampleY = (int)((float)y - offsetY);
            if (sampleX >= 0 && sampleX < input->width &&
                sampleY >= 0 && sampleY < input->height) {
                destination[x] = source[halfStride * sampleY + sampleX];
                destinationMask[x] = sourceMask[maskStride * sampleY + sampleX];
            }
        }
    }
    {
        int bytes = maskStride * inputMask->height;
        bytes += 16;
        bcopy(output, input, stride * input->height + bytes);
    }
    resource_free(output);
}

void *func_00208900(int slot, int key, int variant, int directoryIndex,
                   int selector_d, int selector_c, int selected)
{
    CombatPoseScratch scratch;
    CombatPoseBounds bounds;
    int resolved, handle;
    u32 index;
    CombatPosePoolRecord *record;
    u8 *slotBase;
    int width, height, stride, alphaStride, pixelBytes, bytes;
    CombatImage *output, *outputMask, *input, *maskBase, *inputMask;
    u8 *sourceRow, *maskRow, *destinationRow, *alphaRow;
    int sourceStride, maskStride, returnedMaskStride, y, x, dx, dy;
    u8 packed;
    int coverage;

    switch (key) {
    case 0x3B: resolved = 11; break;
    case 0x3C: resolved = 13; break;
    case 0x3D: resolved = 15; break;
    case 0x3E: resolved = 18; break;
    case 0x39: case 0x3F: case 0x40: resolved = 2; break;
    case 0x41: resolved = 3; break;
    case 0x42: resolved = 4; break;
    case 0x43: resolved = 5; break;
    case 0x44: resolved = 6; break;
    case 0x3A: case 0x46: resolved = 8; break;
    default: resolved = selected; break;
    }
    selected = resolved;
    handle = func_002015C8(key, variant, selector_c, selector_d);
    for (index = 0; index < 20; index++) {
        record = &D_801D0728[index];
        if (record->field_00 == handle &&
            battle_art_get_body_variant(key, variant, selector_c, selector_d) == record->field_0C)
            break;
    }
    /* The original waits on this fixed failure condition without rescanning. */
    do {
    } while ((record == 0) | (index >= 20));
    /* Keep the indexed base separate from field_70: its lifetime and 32-bit
     * address addition preserve KMC's stack slot and operand order. */
    slotBase = (u8 *)((u32)slot * 4 + (u32)record);
    if (*(void **)(slotBase + 0x70)) {
        u8 *byteBase = (u8 *)record + slot;
        func_00208508(*(void **)(slotBase + 0x70), 15 - byteBase[0x98]);
    } else {
        bounds = func_00205378(handle, directoryIndex);
        width = bounds.high04 - bounds.low04;
        height = bounds.high08 - bounds.low08;
        stride = func_00201E38(2, width);
        pixelBytes = stride * height;
        alphaStride = func_00201E38(1, width);
        bytes = alphaStride * height + pixelBytes + 16;
        output = resource_alloc(bytes);
        outputMask = (CombatImage *)((u8 *)output + pixelBytes + 8);
        bzero(output, bytes);
        output->field_00 = outputMask->field_00 = 0x36;
        output->field_01 = outputMask->field_01 = 0x34;
        output->field_02 = 0;
        outputMask->field_02 = 4;
        output->field_03 = 2;
        outputMask->field_03 = 1;
        output->width = outputMask->width = width;
        output->height = outputMask->height = height;
        *(void **)(slotBase + 0x70) = output;
        {
            u8 *byteBase = (u8 *)record + slot;
            byteBase[0x98] = 15;
        }
        index = 0;
        while (func_00205608(handle, directoryIndex, index, &scratch.indexed.record)) {
            input = func_00206340(key, variant, &scratch.indexed, selector_d, selector_c, selected, 0);
            maskBase = (CombatImage *)((u8 *)input +
                func_00201E08(input->field_03, input->width, input->height));
            sourceStride = func_00201E38(2, input->width);
            returnedMaskStride = func_00201E38((maskBase + 1)->field_03, (maskBase + 1)->width);
            sourceRow = (u8 *)(input + 1);
            maskRow = (u8 *)(maskBase + 2);
            y = 0;
            dy = scratch.record.field_08 - bounds.low08;
            dx = scratch.record.field_04 - bounds.low04;
            inputMask = maskBase + 1;
            /* Retain the returned stride after advancing to the second header. */
            maskStride = returnedMaskStride;
            destinationRow = (u8 *)output + (stride * dy + 8) + 2 * dx;
            alphaRow = (u8 *)outputMask + (alphaStride * dy + 8) + dx;
            for (; y < input->height; y++) {
                if (inputMask->field_03 == 1) {
                    for (x = 0; x < input->width; x++) {
                        if (maskRow[x]) {
                            alphaRow[x] = maskRow[x];
                            /* Retail reads and writes this destination halfword. */
                            ((volatile u16 *)destinationRow)[x] =
                                ((volatile u16 *)destinationRow)[x];
                        }
                    }
                    /* Branch-local row updates retain the retail allocation;
                     * KMC merges their common tail after register allocation. */
                    sourceRow += sourceStride;
                    maskRow += maskStride;
                    destinationRow += stride;
                    alphaRow += alphaStride;
                } else {
                    for (x = 0; x < input->width; x += 2) {
                        packed = maskRow[x / 2];
                        coverage = packed & 0xF0;
                        if ((u8)coverage) {
                            alphaRow[x] = coverage + ((u8)coverage >> 4);
                            ((u16 *)destinationRow)[x] = ((u16 *)sourceRow)[x];
                        }
                        coverage = packed & 15;
                        if (coverage) {
                            alphaRow[x + 1] = (coverage << 4) + coverage;
                            ((u16 *)destinationRow)[x + 1] = ((u16 *)sourceRow)[x + 1];
                        }
                    }
                    sourceRow += sourceStride;
                    maskRow += maskStride;
                    destinationRow += stride;
                    alphaRow += alphaStride;
                }
            }
            index++;
        }
    }
    return record->field_70[slot];
}
