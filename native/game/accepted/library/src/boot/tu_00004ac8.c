#include "common/bcopy.h"
#include "common/syncprintf.h"
#include "common/types.h"
#include "game/boot_resource_dma.h"
#include "game/resource_probe_bits.h"

typedef void (*ProbeCallback)(void *);

typedef struct ProbeRecord {
    u32 field00;
    u32 field04;
    u32 field08;
    u32 field0C;
} ProbeRecord;

typedef struct ProbeChunkRecord {
    /* Together with the byte input below, preserve the observed store/read order. */
    BootResourceDmaCallback volatile callback;
} ProbeChunkRecord;

extern u8 *D_800A83B8;
extern u8 D_800A83BC;
extern u8 D_800AEFD0[];
extern const char D_800ADE78[];
extern const char D_800ADEA4[];
extern const char D_800ADEC8[];
extern const char D_800ADEE8[];
extern const char D_800ADF08[];
extern volatile u8 D_800C4800;
extern u8 D_800A8240[];

/* Each symbol addresses a separate field in the same 0x1C byte table entry. */
extern u8 D_800A824C[];
extern u8 D_800A8250[];
extern u8 D_800A8254[];
extern u8 D_800A8258[];
extern u8 D_800A825C[];
extern u8 D_800A8260[];
extern u8 D_800A8264[];

s32 func_00005760(s32 id);
void boot_resource_probe_id_materialize(s32 id);
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *record);
extern void boot_resource_probe_dual_callback_materialize(void);
extern void func_00005D9C(s32 id, void *record);
extern void boot_resource_probe_small_record_copy_flag(const void *record);
extern void boot_resource_probe_indexed_record_copy_flag(s32 id, const void *record);
extern void boot_resource_probe_global_cleanup(u32 key);
extern void boot_resource_probe_global_buffer_dual_callback_apply(void);
extern void boot_resource_probe_global_buffer_copy(void *record, u32 offset, u32 bytes);
extern s32 func_00005978(void *record);
extern s32 func_0000581C(s32 id, void *record);
s32 func_00023350(const void *first, const void *second, u32 bytes);
void save_reset_probe_bits(Bits42 *bits);
void boot_resource_probe_large_record_copy_flag(const void *source);

static void boot_resource_probe_chunk_callback_walk(u8 *buffer);
static s32 boot_resource_probe_global_buffer_signature_check(void);

u8 *boot_resource_probe_init(void)
{
    s32 count = 0;
    s32 id;
    u8 empty = 0xFF;
    u8 *slots = D_800AEFD0;

    D_800A83B8 = 0;
    D_800A83BC = 0;
    id = 2;
    do {
        slots[id] = empty;
    } while (--id >= 0);
    if (boot_resource_probe_global_buffer_signature_check()) {
        func_00023940(D_800ADE78);
        for (id = 0; id < 2; id++) {
            boot_resource_probe_id_materialize(id);
        }
        boot_resource_probe_id_materialize(15);
        boot_resource_probe_id_materialize(14);
    } else {
        for (id = 0; id < 2; id++) {
            if (func_00005760(id) == 0) {
                D_800AEFD0[count++] = id;
                func_00023940(D_800ADEA4, id);
            }
        }
        if (func_00005760(15) == 0) {
            D_800AEFD0[count++] = 15;
            func_00023940(D_800ADEC8);
        }
        if (func_00005760(14) == 0) {
            D_800AEFD0[count++] = 14;
            func_00023940(D_800ADEE8);
        }
    }
    boot_resource_probe_global_cleanup(0x37081383);
    return count ? D_800AEFD0 : 0;
}

void boot_resource_probe_finalize(s32 id)
{
    boot_resource_probe_id_materialize(id);
    boot_resource_probe_global_cleanup(0x37081383);
}

void boot_resource_probe_dispatch_prepare(s32 id)
{
    ProbeBitsRecord *small;
    ProbeRecord *record;
    u32 generation;
    s32 count;
    s32 table_offset;
    ProbeCallback callback;

    if (id == 15) {
        boot_resource_probe_dual_callback_materialize();
    } else if (id == 14) {
        small = resource_alloc(0x10);
        bzero(small, 0x10);
        save_store_probe_bits(&small->bits);
        func_00005D9C(14, small);
        boot_resource_probe_small_record_copy_flag(small);
        resource_free(small);
    } else if (id < 2) {
        record = resource_alloc(0x1850);
        generation = record->field0C + 1;
        bzero(record, 0x1850);
        record->field0C = generation;
        if (generation == 0) {
            record->field0C = -1;
        }
        count = 0;
        table_offset = 0;
        do {
            callback = *(ProbeCallback *)(D_800A8254 + table_offset);
            if (callback != 0) {
                callback((u8 *)record + (*(s32 *)(D_800A8258 + table_offset) + 0xC));
            }
            count++;
            table_offset += 0x1C;
        } while (count < 13);
        func_00005D9C(id, record);
        boot_resource_probe_indexed_record_copy_flag(id, record);
        resource_free(record);
    } else {
        func_00023940(D_800ADF08, id);
        for (;;) {
        }
    }
    boot_resource_probe_global_cleanup(0x37081383);
}

void boot_resource_probe_dispatch_apply(s32 id)
{
    ProbeBitsRecord *small;
    u8 *record;
    s32 count;
    s32 table_offset;
    ProbeCallback callback;

    if (id == 15) {
        boot_resource_probe_global_buffer_dual_callback_apply();
    } else if (id == 14) {
        small = resource_alloc(0x10);
        boot_resource_probe_global_buffer_copy(small, 0, 0x10);
        save_load_probe_bits(&small->bits);
        resource_free(small);
    } else {
        record = resource_alloc(0x1850);
        boot_resource_probe_global_buffer_copy(record, id * 0x1850 + 0x10, 0x1850);
        count = 0;
        table_offset = 0;
        do {
            callback = *(ProbeCallback *)(D_800A8250 + table_offset);
            if (callback != 0) {
                callback(record + (*(s32 *)(D_800A8258 + table_offset) + 0xC));
            }
            count++;
            table_offset += 0x1C;
        } while (count < 13);
        resource_free(record);
    }
    boot_resource_probe_global_cleanup(0x37081383);
}

void *boot_resource_probe_dispatch_result_build(s32 id)
{
    u8 *result = 0;
    u8 *source = 0;
    ProbeRecord *record;
    u32 marker;

    if (id == 15) {
        record = resource_alloc(0x4AE8);
        if (!func_00005978(record)) {
            goto cleanup;
        }
        boot_resource_probe_global_buffer_copy(record, 0x30B0, 0x4AE8);
        marker = record->field00;
    } else {
        record = resource_alloc(0x1850);
        if (!func_0000581C(id, record)) {
            goto cleanup;
        }
        boot_resource_probe_global_buffer_copy(record, id * 0x1850 + 0x10, 0x1850);
        marker = record->field0C;
    }
    if (marker != 0) {
        source = (u8 *)record + (*(s32 *)D_800A8258 + 0xC);
    }

cleanup:
    boot_resource_probe_global_cleanup(0x37081383);
    if (source != 0) {
        result = resource_alloc(0x1A);
        bcopy(source, result, 0x1A);
    }
    resource_free(record);
    return result;
}

void boot_resource_probe_global_cleanup(u32 key)
{
    if (D_800A83BC == 1) {
        if (key == 0x37081383) {
            boot_resource_probe_chunk_callback_walk(D_800A83B8);
        }
        D_800A83BC = 0;
    }
    if (D_800A83B8 != 0) {
        resource_free(D_800A83B8);
        D_800A83B8 = 0;
    }
}

static void boot_resource_probe_chunk_callback_walk(u8 *buffer)
{
    ProbeChunkRecord *record;
    s32 offset;

    record = resource_alloc(0x10);
    record->callback = func_0001a4f0;
    if (D_800C4800 == 0) {
        offset = 0;
        do {
            record->callback(offset, buffer + offset, 0x100, 1);
            offset += 0x100;
        } while (offset < 0x8000);
    }
    resource_free(record);
}

void boot_resource_probe_global_buffer_copy(void *destination, u32 source_offset, u32 bytes)
{
    s32 offset;

    if (D_800A83B8 == 0) {
        D_800A83B8 = resource_alloc(0x8000);
        offset = 0;
        do {
            func_0001a4f0(offset, D_800A83B8 + offset, 0x100, 0);
            offset += 0x100;
        } while (offset < 0x8000);
    }
    bcopy(D_800A83B8 + source_offset, destination, bytes);
}

static inline void read_probe(s32 offset, void *signature, u32 bytes)
{
    s32 position;
    if (D_800A83B8 == 0) {
        D_800A83B8 = resource_alloc(0x8000);
        for (position = 0; position < 0x8000; position += 0x100) {
            func_0001a4f0(position, D_800A83B8 + position, 0x100, 0);
        }
    }
    bcopy(D_800A83B8 + offset, signature, bytes);
}

static s32 boot_resource_probe_global_buffer_signature_check(void)
{
    u32 signature[2];
    s32 limit = 2;
    s32 index = 0;
    u32 *sample = signature;
    s32 offset = 0x14;

    do {
        read_probe(offset, sample, sizeof(signature));
        if (func_00023350(D_800A8240, signature, sizeof(signature)) == 0) {
            return 0;
        }
        offset += 0x1850;
        index++;
    } while (index < limit);
    read_probe(0x30B4, signature, sizeof(signature));
    if (func_00023350(D_800A8240, signature, sizeof(signature)) == 0) {
        return 0;
    }
    read_probe(4, signature, sizeof(signature));
    return func_00023350(D_800A8240, signature, sizeof(signature)) != 0;
}

static inline void copy_header(void *record, u32 bytes)
{
    s32 offset;
    if (D_800A83B8 == 0) {
        D_800A83B8 = resource_alloc(0x8000);
        for (offset = 0; offset < 0x8000; offset += 0x100) {
            func_0001a4f0(offset, D_800A83B8 + offset, 0x100, 0);
        }
    }
    bcopy(record, D_800A83B8 + 0x30B0, bytes);
    D_800A83BC = 1;
}

void boot_resource_probe_id_materialize(s32 id)
{
    u32 header[3];
    s32 index, offset;
    u8 *record;
    ProbeCallback callback;

    if (id == 14) {
        ProbeBitsRecord *small = resource_alloc(sizeof(*small));
        bzero(small, sizeof(*small));
        save_reset_probe_bits(&small->bits);
        func_00005D9C(14, small);
        boot_resource_probe_small_record_copy_flag(small);
        resource_free(small);
    } else if (id == 15) {
        bzero(header, sizeof(header));
        bcopy(D_800A8240, header + 1, 8);
        copy_header(header, sizeof(header));
    } else {
        record = resource_alloc(0x1850);
        bzero(record, 0x1850);
        for (index = 0, offset = 0; index < 13; index++, offset += 0x1C) {
            callback = *(ProbeCallback *)(D_800A824C + offset);
            if (callback != 0) {
                callback(record + (*(s32 *)(D_800A8258 + offset) + 0xC));
            }
        }
        func_00005D9C(id, record);
        boot_resource_probe_indexed_record_copy_flag(id, record);
        resource_free(record);
    }
}

void boot_resource_probe_dual_callback_materialize(void)
{
    u8 *record = resource_alloc(0x4AE8);
    s32 index;
    s32 offset;
    ProbeCallback callback;

    bzero(record, 0x4AE8);
    for (index = 0, offset = 0; index < 13; index++, offset += 0x1C) {
        callback = *(ProbeCallback *)(D_800A8254 + offset);
        if (callback != 0) {
            callback(record + (*(s32 *)(D_800A8258 + offset) + 0xC));
        }
    }
    for (index = 0, offset = 0; index < 13; index++, offset += 0x1C) {
        callback = *(ProbeCallback *)(D_800A8260 + offset);
        if (callback != 0) {
            callback(record + (*(s32 *)(D_800A8264 + offset) + 0x1850));
        }
    }
    func_00005D9C(15, record);
    boot_resource_probe_large_record_copy_flag(record);
    resource_free(record);
}

void boot_resource_probe_global_buffer_dual_callback_apply(void)
{
    ProbeRecord *record;
    s32 offset;
    s32 count;
    s32 table_offset;
    ProbeCallback callback;

    record = resource_alloc(0x4AE8);
    if (D_800A83B8 == 0) {
        D_800A83B8 = resource_alloc(0x8000);
        offset = 0;
        do {
            func_0001a4f0(offset, D_800A83B8 + offset, 0x100, 0);
            offset += 0x100;
        } while (offset < 0x8000);
    }
    bcopy(D_800A83B8 + 0x30B0, record, 0x4AE8);
    if (record->field00 != 0) {
        count = 0;
        table_offset = 0;
        do {
            callback = *(ProbeCallback *)(D_800A8250 + table_offset);
            if (callback != 0) {
                callback((u8 *)record + (*(s32 *)(D_800A8258 + table_offset) + 0xC));
            }
            count++;
            table_offset += 0x1C;
        } while (count < 13);

        count = 0;
        table_offset = 0;
        do {
            callback = *(ProbeCallback *)(D_800A825C + table_offset);
            if (callback != 0) {
                callback((u8 *)record + (*(s32 *)(D_800A8264 + table_offset) + 0x1850));
            }
            count++;
            table_offset += 0x1C;
        } while (count < 13);
    }
    resource_free(record);
}
