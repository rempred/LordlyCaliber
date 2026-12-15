/*
 * Load compressed effect assets using the D_80220210 resource
 * keys. Resolve model offsets within each ResourceBlock
 * and manage the resources used by its records.
 */
#include "game/effect_model_e06_internal.h"

typedef struct ResourceRecord10 {
    u16 unknown00;
    u16 flags02;
    u16 unknown04;
    u16 unknown06;
    u16 unknown08;
} ResourceRecord10;

typedef struct ResourceBlock {
    u32 unknown00;
    u32 count04;
    u32 **tables08;
    ResourceRecord10 *records0C;
    void *data10;
    u32 *offsets14;
    u32 *offsets18;
} ResourceBlock;

typedef struct ResourceSlot {
    u16 unknown00;
    u16 code02;
    s32 key04;
    s32 key08;
    void *data0C;
    u16 next;
    u16 unknown12;
} ResourceSlot;

extern void **D_80220F20;

static u16 D_80220D40;
static void *D_80220D44;
static s32 D_80220D48;

extern u32 D_80220210[];

extern u32 resource_read_header_size(u32 key);
extern void *resource_dma_read(void *dest, u32 key);
extern u32 func_0000ABE0(const u8 *data);
extern u32 boot_lzss_decompress(u8 *dest, const u8 *source);
extern void func_00260B44(void *data);
extern ResourceSlot *func_00260B98(void);

void func_00260DA0(void)
{
    D_80220F20 = resource_alloc(0x8000);
    D_80220D48 = 0;
    D_80220D44 = 0;
    D_80220D40 = 0;
}

void func_00260DDC(void)
{
    resource_free(D_80220F20);
}

void func_00260E00(u16 code, s32 index)
{
    u32 key;
    s32 size;

    if (index > 0) {
        key = D_80220210[code];
        if (key != 0) {
            if ((D_80220D40 != code) || ((u32)D_80220D44 != key) ||
                (D_80220D48 != index)) {
                size = (s32)resource_read_header_size(key);
                if (index >= size / 4) {
                    /* Preserve the separate retail failure loops. */
                    for (;;) {
                    }
                }
                if ((size == 0) | (size > 0x7FFF)) {
                    for (;;) {
                    }
                }
                resource_dma_read(D_80220F20, key);
                size = (s32)resource_read_header_size((u32)D_80220F20[index]);
                if ((size == 0) | (size > 0x7FFF)) {
                    for (;;) {
                    }
                }
                resource_dma_read(D_80220F20, (u32)D_80220F20[index]);
                return;
            }
            return;
        }
    }
    for (;;) {
    }
}

static void *func_00260F30(u16 code, s32 index)
{
    void *data;
    u32 key;
    void *buffer;
    s32 size;

    if (index > 0) {
        key = D_80220210[code];
        if (key != 0) {
            if ((D_80220D40 != code) || ((u32)D_80220D44 != key) ||
                (D_80220D48 != index)) {
                size = (s32)resource_read_header_size(key);
                if (index >= size / 4) {
                    for (;;) {
                    }
                }
                if ((size == 0) | (size > 0x7FFF)) {
                    for (;;) {
                    }
                }
                resource_dma_read(D_80220F20, key);
                size = (s32)resource_read_header_size((u32)D_80220F20[index]);
                if ((size == 0) | (size > 0x7FFF)) {
                    for (;;) {
                    }
                }
                resource_dma_read(D_80220F20, (u32)D_80220F20[index]);
            }
            goto copy_data;
        }
    }
    for (;;) {
    }

copy_data:
    buffer = D_80220F20;
    data = resource_alloc(func_0000ABE0(buffer));
    if (data != 0) {
        boot_lzss_decompress(data, buffer);
        return data;
    } else {
        /* Retail spins if the allocation fails. */
        for (;;) {
        }
    }
}

static void func_0026109C(ResourceBlock *block)
{
    u32 i;
    u32 j;
    u32 *entries;
    u32 *record;
    u16 flags;

    block->tables08 = (u32 **)((u8 *)block->tables08 + (u32)block);
    block->records0C = (ResourceRecord10 *)((u8 *)block->records0C + (u32)block);
    block->data10 = (u8 *)block->data10 + (u32)block;
    if (block->offsets14 != 0) {
        block->offsets14 = (u32 *)((u8 *)block->offsets14 + (u32)block);
    }
    block->offsets18 = (u32 *)((u8 *)block->offsets18 + (u32)block);

    for (i = 0; i < block->count04; i++) {
        if (block->tables08[i] != 0) {
            block->tables08[i] = (u32 *)((u8 *)block->tables08[i] + (u32)block);
            entries = block->tables08[i];
            j = 0;
            do {
                j++;
                if (*entries != 0) {
                    record = (u32 *)(*entries + (u32)block);
                    *entries = (u32)record;
                    *record += (u32)block;
                }
                entries++;
            } while (j < 10);
        }
    }
    for (i = 0; i < block->count04; i++) {
        flags = block->records0C[i].flags02;
        if (flags & 0x8000) {
            j = flags & 0x7FFF;
            block->offsets14[j] += (u32)block;
        }
    }
    for (i = 0; i < block->count04; i++) {
        if (block->offsets18[i] != 0) {
            block->offsets18[i] += (u32)block;
        }
    }
}

static inline void register_resource(ResourceSlot *slot, void *data, u16 code, s32 key)
{
    slot->unknown00 = 1;
    slot->data0C = data;
    slot->code02 = code;
    slot->key04 = key;
    slot->key08 = 0;
}

void *func_002611F4(s32 key04)
{
    void *data = 0;
    ResourceSlot *slot;

    if (key04 > 0) {
        data = func_00260B0C(3, key04, 0);
        if (data != 0) {
            func_00260B44(data);
            return data;
        }
        slot = func_00260B98();
        if (slot != 0) {
            data = func_00260F30(3, key04);
            if (data != 0) {
                func_0026109C(data);
                register_resource(slot, data, 3, key04);
            } else {
                /* Retail spins if the resource allocation fails. */
                for (;;) {
                }
            }
        }
    }
    return data;
}

void *func_002612B4(s32 key04)
{
    void *data = 0;
    ResourceSlot *slot;

    if (key04 > 0) {
        data = func_00260B0C(4, key04, 0);
        if (data != 0) {
            func_00260B44(data);
            return data;
        }
        slot = func_00260B98();
        if (slot != 0) {
            data = func_00260F30(4, key04);
            if (data != 0) {
                register_resource(slot, data, 4, key04);
            } else {
                /* Retail spins if the resource allocation fails. */
                for (;;) {
                }
            }
        }
    }
    return data;
}

void *func_00261368(s32 key04)
{
    void *data = 0;
    ResourceSlot *slot;

    if (key04 > 0) {
        data = func_00260B0C(5, key04, 0);
        if (data != 0) {
            func_00260B44(data);
            return data;
        }
        slot = func_00260B98();
        if (slot != 0) {
            data = func_00260F30(5, key04);
            if (data != 0) {
                register_resource(slot, data, 5, key04);
            }
        }
    }
    return data;
}

void *func_00261410(s32 key04)
{
    void *data = 0;
    ResourceSlot *slot;

    if (key04 > 0) {
        data = func_00260B0C(6, key04, 0);
        if (data != 0) {
            func_00260B44(data);
            return data;
        }
        slot = func_00260B98();
        if (slot != 0) {
            data = func_00260F30(6, key04);
            if (data != 0) {
                register_resource(slot, data, 6, key04);
            }
        }
    }
    return data;
}

void *func_002614B8(s32 key04)
{
    void *data = 0;
    ResourceSlot *slot;

    if (key04 > 0) {
        data = func_00260B0C(7, key04, 0);
        if (data != 0) {
            func_00260B44(data);
            return data;
        }
        slot = func_00260B98();
        if (slot != 0) {
            data = func_00260F30(7, key04);
            if (data != 0) {
                register_resource(slot, data, 7, key04);
            }
        }
    }
    return data;
}

void *func_00261560(s32 key04)
{
    void *data = 0;
    ResourceSlot *slot;

    if (key04 > 0) {
        data = func_00260B0C(8, key04, 0);
        if (data != 0) {
            func_00260B44(data);
            return data;
        }
        slot = func_00260B98();
        if (slot != 0) {
            data = func_00260F30(8, key04);
            if (data != 0) {
                register_resource(slot, data, 8, key04);
            }
        }
    }
    return data;
}

void *func_00261608(u16 code, s32 key04)
{
    void *data;
    /* Keep this cached result separate from data. KMC otherwise folds the
     * return paths together or moves the normal return past the default spin. */
    void *cachedResult;
    ResourceSlot *slot;
    u16 slotCode;

    switch (code) {
    case 4:
        data = 0;
        if (key04 > 0) {
            data = func_00260B0C(4, key04, 0);
            if (data != 0) {
                goto cached;
            }
            slot = func_00260B98();
            if (slot != 0) {
                data = func_00260F30(4, key04);
                if (data != 0) {
                    slot->unknown00 = 1;
                    slotCode = 4;
                    goto register_slot;
                } else {
                    /* This code retains its separate allocation-failure spin. */
                    for (;;) {
                    }
                }
            }
        }
        return data;
    case 7:
        data = 0;
        if (key04 > 0) {
            data = func_00260B0C(7, key04, 0);
            if (data != 0) {
                goto cached;
            }
            slot = func_00260B98();
            if (slot != 0) {
                data = func_00260F30(7, key04);
                if (data != 0) {
                    slot->unknown00 = 1;
                    slotCode = 7;
                    goto register_slot;
                }
            }
        }
        return data;
    case 8:
        data = 0;
        if (key04 > 0) {
            data = func_00260B0C(8, key04, 0);
            if (data != 0) {
cached:
                func_00260B44(data);
                cachedResult = data;
                goto cached_done;
            }
            slot = func_00260B98();
            if (slot != 0) {
                data = func_00260F30(8, key04);
                if (data != 0) {
                    slot->unknown00 = 1;
                    slotCode = 8;
register_slot:
                    slot->data0C = data;
                    slot->code02 = slotCode;
                    slot->key04 = key04;
                    slot->key08 = 0;
                }
            }
        }
        return data;
    default:
        /* Retail spins for an unsupported code. */
        for (;;) {
        }
    }
cached_done:
    return cachedResult;
}

/* Literal-code helpers avoid a code parameter kept live across the calls. */
static inline void *load_resource_5(s32 key04)
{
    void *data = 0;
    ResourceSlot *slot;

    if (key04 > 0) {
        data = func_00260B0C(5, key04, 0);
        if (data != 0) {
            func_00260B44(data);
            return data;
        }
        slot = func_00260B98();
        if (slot != 0) {
            data = func_00260F30(5, key04);
            if (data != 0) {
                slot->unknown00 = 1;
                slot->data0C = data;
                slot->code02 = 5;
                slot->key04 = key04;
                slot->key08 = 0;
            }
        }
    }
    return data;
}

static inline void *load_resource_6(s32 key04)
{
    void *data = 0;
    ResourceSlot *slot;

    if (key04 > 0) {
        data = func_00260B0C(6, key04, 0);
        if (data != 0) {
            func_00260B44(data);
            return data;
        }
        slot = func_00260B98();
        if (slot != 0) {
            data = func_00260F30(6, key04);
            if (data != 0) {
                slot->unknown00 = 1;
                slot->data0C = data;
                slot->code02 = 6;
                slot->key04 = key04;
                slot->key08 = 0;
            }
        }
    }
    return data;
}

s32 func_002617B0(ResourceBlock *block)
{
    s32 remaining = block->count04;
    ResourceRecord10 *record = block->records0C;
    s32 foundFlag = 0;
    u16 code;

    for (; remaining > 0; remaining--, record++) {
        if (record->unknown06 != 0) {
            load_resource_6(record->unknown06);
            load_resource_5(record->unknown00);
            code = record->flags02;
            if (code & 0x8000) {
                foundFlag = 1;
            } else if (code != 0) {
                /* Keep this final load in the record loop: these early exits
                 * use its update path. An inline return changes KMC's delay slots. */
                s32 key04 = code;
                void *data;
                ResourceSlot *slot;

                if (key04 <= 0) {
                    continue;
                }
                data = func_00260B0C(4, key04, 0);
                if (data != 0) {
                    func_00260B44(data);
                    continue;
                }
                slot = func_00260B98();
                if (slot == 0) {
                    continue;
                }
                data = func_00260F30(4, key04);
                if (data != 0) {
                    slot->unknown00 = 1;
                    slot->data0C = data;
                    slot->code02 = 4;
                    slot->key04 = key04;
                    slot->key08 = 0;
                } else {
                    for (;;) {
                    }
                }
            }
        }
    }
    return foundFlag;
}

void func_002619A4(ResourceBlock *block)
{
    s32 remaining = block->count04;
    ResourceRecord10 *record = block->records0C;
    u16 code;

    for (; remaining > 0; remaining--, record++) {
        if (record->unknown06 != 0) {
            func_00260CE0(6, record->unknown06, 0);
            if (record->unknown00 != 0) {
                func_00260CE0(5, record->unknown00, 0);
            }
            code = record->flags02;
            if (code & 0x8000) {
                continue;
            }
            if (code == 0) {
                continue;
            }
            func_00260CE0(4, code, 0);
        }
    }
}

s32 func_00261A44(ResourceBlock *block, u16 resourceCode, s32 offset, u16 unused0C, s32 unused10)
{
    s32 foundFlag = 0;
    ResourceRecord10 *record = block->records0C;
    s32 remaining = block->count04;
    u16 flags;

    for (; remaining > 0; remaining--, record++) {
        if (record->unknown06 != 0) {
            load_resource_6(record->unknown06);
            load_resource_5(record->unknown00);
            flags = record->flags02;
            if (flags & 0x8000) {
                foundFlag = 1;
            } else {
                func_00261608(resourceCode, flags + offset);
            }
        }
    }
    return foundFlag;
}

void func_00261BD4(ResourceBlock *block, u16 resourceCode, s32 offset, u16 unused0C, s32 unused10)
{
    ResourceRecord10 *record = block->records0C;
    s32 remaining = block->count04;
    u16 code;

    for (; remaining > 0; remaining--, record++) {
        if (record->unknown06 != 0) {
            func_00260CE0(6, record->unknown06, 0);
            if (record->unknown00 != 0) {
                func_00260CE0(5, record->unknown00, 0);
            }
            code = record->flags02;
            if (code & 0x8000) {
                continue;
            }
            func_00260CE0(resourceCode, code + offset, 0);
        }
    }
}
