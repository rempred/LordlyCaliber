#include "common/types.h"

typedef struct TextNode {
    struct TextNode *next;
    struct TextNode *prev;
    u8 data[0x70];
    u16 id;
    u8 value;
    u8 pad7B[5];
} TextNode;
extern TextNode *D_80190F48, *D_80190F4C;
extern u8 *D_80190F50;
extern u32 D_80190F40;
extern void func_0002de50(u32 rom, u8 *destination, u32 length);
extern void func_00050b08(s32 source, u8 *destination);

u8 *func_00050d20(s32 id)
{
    u8 storage[0x38];
    u8 *buffer;
    s32 source_offset = 0;
    TextNode *tail, *head, *previous;
    u16 old_id = D_80190F48->id;
    int narrow;
    u32 parity;

    if (old_id < 0x1000) {
        D_80190F50[old_id >> 3] &= ~(1 << (old_id & 7));
    }
    D_80190F50[id >> 3] |= 1 << (id & 7);
    tail = D_80190F48;
    head = D_80190F4C;
    previous = tail->prev;
    D_80190F4C = tail;
    D_80190F48 = previous;
    previous->next = 0;
    head->prev = tail;
    tail->next = head;
    tail->prev = 0;
    tail->id = id;

    buffer = (u8 *)((u32)(storage + 15) & ~15U);
    narrow = 0;
    if (id >= 0x200) {
        id -= 0x200;
    } else if (id >= 0x100) {
        id -= 0x100;
        narrow = 1;
    }
    if (!narrow) {
        source_offset = D_80190F40 + id * 39U;
        func_0002de50((u32)source_offset & ~1U, buffer, 40);
        parity = (u32)source_offset & 1;
        func_00050b08((u32)buffer | parity, D_80190F4C->data);
        D_80190F4C->value = 0;
    } else {
        u8 *out;
        s32 i;
        source_offset = D_80190F40 + id * 16;
        func_0002de50(source_offset, buffer, 16);
        source_offset = 0;
        out = D_80190F4C->data;
        for (i = 0; i < 32; i++) {
            s32 byte = buffer[source_offset];
            switch (i & 3) {
            case 0:
                source_offset++;
                out[0] = ((byte >> 2) & 0x30) | ((byte >> 4) & 3);
                out[1] = ((byte << 2) & 0x30) | (byte & 3);
                break;
            case 1:
                source_offset++;
                out[2] = ((byte >> 2) & 0x30) | ((byte >> 4) & 3);
                out[3] = ((byte << 2) & 0x30) | (byte & 3);
                break;
            case 2:
                out[4] = 0;
                out[5] = 0;
                break;
            case 3:
                out[6] = 0;
                out[7] = 0;
                out += 8;
                break;
            }
        }
        D_80190F4C->value = 1;
    }
    return D_80190F4C->data;
}
