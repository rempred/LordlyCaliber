/*
 * Share stage map sprite resources through Ovl08ResourceSlot entries.
 * Count references, copy frame indices and colors, and track the
 * last display list and image used for drawing.
 */
#include "common/bcopy.h"
#include "game/combat_draw_commands.h"
#include "game/ovl08_marker.h"
#include "game/ovl08_resource_slots.h"

typedef struct {
    u16 *colors[3];
    u8 *indices[3];
} ResourceFrames;

typedef struct MapObj {
    void (*fn)(struct MapObj *self);
} MapObj;

static s32 D_801FDA10;
static s32 *D_801FDA14;
static s32 D_801FDA18;

u8 D_801FDA02;
u8 D_801FDA24;
Ovl08ResourceSlot *D_801FDA54;

/* KMC schedules this cursor through its nonvolatile view. */
extern CombatDrawCommand *gTitleCardDisplayListCursor;
extern s32 D_801FDA1C;
extern s32 D_801FDA20;

static CombatDrawCommand D_801FCF70[] = {
    { 0xE7000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE200001C, 0x00504A50 },
    { 0xE2001D00, 0x00000004 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_801FCF98[] = {
    { 0xE7000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE200001C, 0x00504240 },
    { 0xDF000000, 0x00000000 },
};
static u32 sListPadding[2] = { 0 };

static inline void release_slot(Ovl08ResourceSlot *slot)
{
    Ovl08ResourceMessage *message = &slot->message;
    switch (slot->kind) {
    case 2:
        boot_command_stream_resource_node_dispatch(message->request.key, message->request.index, -17);
        break;
    case 3:
        boot_command_stream_resource_node_dispatch(message->request.key, message->request.index, -20,
                                                   message->request.variant);
        break;
    case 4:
    case 5:
        boot_command_stream_resource_node_dispatch(0x0209D322, message->short_key, -17);
        break;
    case 6:
        resource_free(slot->resource);
        break;
    }
    slot->next = D_801FDA02;
    D_801FDA02 = slot - D_801FDA54;
    slot->kind = 0;
    slot->references = 0;
}

static inline Ovl08ResourceSlot *find_resource(void *resource)
{
    Ovl08ResourceSlot *slot = 0;
    s32 i;
    for (i = 0; i < D_801FDA00; i++) {
        Ovl08ResourceSlot *entry = &D_801FDA54[i];
        if (entry->kind && entry->resource == resource) {
            slot = entry;
            break;
        }
    }
    return slot;
}

void func_00145290(void *resource)
{
    Ovl08ResourceSlot *slot = find_resource(resource);
    if (!slot) {
        for (;;) {
        }
    }
    if (--slot->references == 0) {
        release_slot(slot);
    }
}

static inline void set_frame_storage(ResourceFrames *frames, s32 frame_count, s32 color_words,
                                         s32 index_words)
{
    s32 i, total;
    u32 offset;
    ResourceFrames *row;
    i = 0;
    total = 0;
    row = frames;
    offset = sizeof(*frames);
frame:
    /* KMC barrier: preserves frames register allocation and prevents loop hoisting. */
    do {
        u8 *indices;
        u16 *colors = (u16 *)((u8 *)frames + offset);
        offset += color_words * 8;
        total += color_words;
        indices = (u8 *)frames + offset;
        offset += index_words * 8;
        total += index_words;
        row->colors[0] = colors;
        row->indices[0] = indices;
        row = (ResourceFrames *)((u8 *)row + sizeof(row->colors[0]));
        ++i;
        if (i < frame_count)
            goto frame;
    } while (0);
    if (total != (color_words + index_words) * frame_count) {
        for (;;) {
        }
    }
}

u8 *func_001453E8(u16 variant)
{
    s32 frame_count, color_words, index_words;
    ResourceFrames *frames;
    s32 i, image_size;
    u8 *image;
    frame_count = 3;
    color_words = 0x100;
    index_words = 0x40;
    frames = resource_alloc(0x1E20);
    set_frame_storage(frames, frame_count, color_words, index_words);
    image = func_0014595C(0x4F4);
    image_size = 0x400;
    for (i = 0; i < frame_count; i++) {
        u8 *source = func_00145914(0x4F5 + i);
        func_00145C4C(source, image, variant, frames->colors[i], image_size);
        func_00145C14(source, frames->indices[i], image_size);
        func_00145290(source);
    }
    func_00145290(image);
    return (u8 *)frames;
}

static inline s32 message_differs(u8 *stored, u8 *requested, s32 remaining)
{
    do {
        if (*stored != *requested) {
            return 1;
        }
        stored++;
        requested++;
    } while (--remaining);
    return 0;
}

static inline Ovl08ResourceSlot *find_slot(s32 kind, Ovl08ResourceMessage *message)
{
    s32 i;
    Ovl08ResourceSlot *match = 0;
    i = 0;
    if (D_801FDA00 > 0)
        do {
            Ovl08ResourceSlot *slot = (Ovl08ResourceSlot *)(i * sizeof(*slot) + (u32)D_801FDA54);
            if (slot->kind == (u8)kind && !message_differs(slot->message.bytes, message->bytes, 8)) {
                match = (Ovl08ResourceSlot *)(i * sizeof(*slot) + (u32)D_801FDA54);
                break;
            }
        } while (++i < D_801FDA00);
    return match;
}

static inline Ovl08ResourceSlot *allocate_slot(void)
{
    Ovl08ResourceSlot *slot;
    if (D_801FDA02 == 0xFF) {
        for (;;) {
        }
    }
    slot = &D_801FDA54[D_801FDA02];
    D_801FDA02 = slot->next;
    slot->kind = 0;
    slot->references = 0;
    slot->resource = 0;
    bzero(&slot->message, 8);
    return slot;
}

u8 *func_00145538(s32 kind, void *request)
{
    /* Retail leaves eight bytes between the outgoing arguments and saved registers. */
    s32 frame_space[2];
    Ovl08ResourceMessage *message;
    s32 resource_kind;
    Ovl08ResourceSlot *slot;
    message = request;
    resource_kind = kind;
    slot = find_slot(resource_kind, message);
    if (slot) {
        if (slot->references > 0xFFFEU) {
            for (;;) {
            }
        }
        slot->references++;
    } else {
        slot = allocate_slot();
        slot->kind = resource_kind;
        slot->references = 1;
        bcopy(message, &slot->message, 8);
        resource_kind = (u8)resource_kind;
        switch ((u8)resource_kind) {
        case 2:
            slot->resource = boot_command_stream_dispatch(message->request.key, message->request.index, -2);
            break;
        case 3:
            slot->resource = boot_command_stream_dispatch(message->request.key, message->request.index, -3,
                                                          message->request.variant);
            break;
        case 4:
            slot->resource = boot_command_stream_dispatch(0x0209D322, message->short_key, -10);
            break;
        case 5:
            slot->resource = boot_command_stream_dispatch(0x0209D322, message->short_key, -1);
            break;
        case 6:
            slot->resource = func_001453E8(message->bytes[0]);
            break;
        }
    }
    return slot->resource;
}

void func_00145758(s32 key, u8 index)
{
    Ovl08ResourceMessage message;
    Ovl08ResourceMessage *request = &message;

    bzero(request, sizeof(message));
    message.request.key = key;
    message.request.index = index;
    func_00145538(2, request);
}

u8 *func_001457B0(s32 key, u8 index, u8 variant)
{
    Ovl08ResourceMessage message;
    Ovl08ResourceMessage *request = &message;

    bzero(request, sizeof(message));
    message.request.key = key;
    message.request.index = index;
    message.request.variant = variant;
    return func_00145538(3, request);
}

u8 *func_00145818(u32 key, u8 index, u8 variant)
{
    Ovl08ResourceMessage storage[2];
    Ovl08ResourceSlot *slot;
    Ovl08ResourceMessage *message = storage;
    bzero(storage, 8);
    message->request.key = key;
    message->request.index = index;
    message->request.variant = variant;
    slot = find_slot(3, storage);
    if (!slot) {
        for (;;) {
        }
    }
    return slot->resource;
}

u8 *func_00145914(u16 index)
{
    Ovl08ResourceMessage message;
    Ovl08ResourceMessage *request = &message;

    bzero(request, sizeof(message));
    message.short_key = index;
    return func_00145538(4, request);
}

u8 *func_0014595C(u16 index)
{
    Ovl08ResourceMessage message;
    Ovl08ResourceMessage *request = &message;

    bzero(request, sizeof(message));
    message.short_key = index;
    return func_00145538(5, request);
}

u8 *func_001459A4(u8 palette)
{
    Ovl08ResourceMessage message;
    Ovl08ResourceMessage *request = &message;

    bzero(request, sizeof(message));
    message.bytes[0] = palette;
    return func_00145538(6, request);
}

void func_001459EC(void)
{
    s32 i;
    for (i = 0; i < D_801FDA00; i++) {
        Ovl08ResourceSlot *slot = (Ovl08ResourceSlot *)(i * sizeof(*slot) + (u32)D_801FDA54);
        if (slot->kind) {
            release_slot((Ovl08ResourceSlot *)(i * sizeof(*slot) + (u32)D_801FDA54));
        }
    }
    D_801FDA54 = resource_free(D_801FDA54);
}

void func_00145B40(void)
{
    s32 i;
    D_801FDA00 = 0x20;
    D_801FDA54 = resource_alloc(0x280);
    bzero(D_801FDA54, 0x280);
    for (i = 0; i < D_801FDA00 - 1; i++) {
        D_801FDA54[i].kind = 0;
        D_801FDA54[i].next = i + 1;
    }
    D_801FDA54[i].kind = 0;
    D_801FDA54[i].next = 0xFF;
    D_801FDA02 = 0;
}

void func_00145C14(unsigned char *src, unsigned char *dst, int size)
{
    int remaining = size - (size / 2);

    if (remaining > 0) {
        do {
            *dst++ = *src++;
            remaining--;
        } while (remaining > 0);
    }
}

void func_00145C4C(u8 *source, u8 *image, u16 variant, u16 *colors, s32 size)
{
    u16 *palette;
    if (image[0] < 2) {
        palette = (u16 *)(image + 8);
    } else if (variant == 0) {
        palette = (u16 *)(image + 8);
    } else {
        palette = (u16 *)(image + 0x208);
    }
    source += size / 2;
    for (; size > 0; size--) {
        *colors++ = palette[*source++];
    }
}

void func_00145CB0(void)
{
    D_801FDA10 = 105;
    D_801FDA14 = resource_alloc(0x1A4);
    bzero(D_801FDA14, 0x1A4);
    D_801FDA18 = 0;
}

void func_00145CF4(void)
{
    resource_free(D_801FDA14);
}

void func_00145D18(void)
{
    D_801FDA18 = 0;
    D_801FDA1C = 0;
    D_801FDA20 = 0;
    D_801FDA24 = 0;
}

void func_00145D3C(void)
{
    s32 i;
    MapObj *object;
    for (i = D_801FDA18 - 1; i >= 0; i--) {
        object = ((MapObj **)D_801FDA14)[i];
        if (object != 0) {
            object->fn(object);
        }
    }
}

void func_00145D9C(s32 value)
{
    D_801FDA14[D_801FDA18++] = value;
}

void func_00145DC8(int *destination, int value)
{
    *destination = value;
}

void func_00145DD0(void *state, int value)
{
    ((int *)state)[1] = value;
}

void func_00145DD8(int value)
{
    D_801FDA1C = value;
}

int func_00145DE4(int value)
{
    return D_801FDA1C == value;
}

void func_00145DF8(int value)
{
    D_801FDA20 = value;
}

int func_00145E04(int value)
{
    return D_801FDA20 == value;
}

void func_00145E18(s32 on)
{
    CombatDrawCommand *command;
    if (on != 0) {
        if (D_801FDA24 != 1) {
            D_801FDA24 = 1;
            command = gTitleCardDisplayListCursor++;
            command->first = 0xDE000000;
            command->second = (u32)D_801FCF70;
        }
    } else if (D_801FDA24 != 2) {
        D_801FDA24 = 2;
        command = gTitleCardDisplayListCursor++;
        command->first = 0xDE000000;
        command->second = (u32)D_801FCF98;
    }
}
