#include "game/army_org.h"

typedef struct {
    u8 reserved_00[4];
    s16 x;
    s16 y;
    u8 image_index;
    u8 reserved_09;
} ListElement;

typedef struct {
    ListElement elements[8];
    s32 field_50;
    s32 count;
    s32 resource_index;
} ListPage;

typedef struct {
    s8 resource_index;
    u8 elements[8][3];
} PageData;

typedef struct {
    u8 reserved_000[0x34];
    void *first[2];
    u8 reserved_03C[4];
    void *second[2];
    u8 reserved_048[8];
    void *first_copy;
    void *second_copy;
    u8 reserved_058[0x1AB8 - 0x58];
    ListPage pages[2];
    u8 reserved_1B70[0x1BD8 - 0x1B70];
    u8 active;
} PageWorkspace;

extern PageData D_801EF018[];
void *resource_free(void *pointer);
void *resource_alloc(u32 bytes);
u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *destination, u32 key);
void *resource_load_decompressed(u32 key);

/* The two resource keys select tables of keys for individually loaded entries. */
enum { FIRST_TABLE_KEY = 0x01DEA00A, SECOND_TABLE_KEY = 0x01DEC07C };

#define PAGE_WORKSPACE ((PageWorkspace *)g_army_org_workspace)
#define CLEAR_RESOURCE(pointer) { \
    if (pointer) { \
        resource_free(pointer); \
        pointer = 0; \
    } \
}

void func_000ad6e0(s32 page, s32 layout, u8 both)
{
    u32 *addresses;
    PageData *row;
    s32 element_index;
    s32 buffer;

    PAGE_WORKSPACE->pages[page].count = 0;
    PAGE_WORKSPACE->pages[page].resource_index = D_801EF018[layout].resource_index;
    row = &D_801EF018[layout];
    for (element_index = 0; element_index < 8; element_index++) {
        ListElement *element = &PAGE_WORKSPACE->pages[page].elements[element_index];
        element->x = (s8)row->elements[element_index][0];
        element->y = (s8)row->elements[element_index][1];
        element->image_index = row->elements[element_index][2];
        if (element->x >= 0) {
            PAGE_WORKSPACE->pages[page].count++;
        }
    }

    buffer = !PAGE_WORKSPACE->active;
    CLEAR_RESOURCE(PAGE_WORKSPACE->first[buffer]);
    addresses = resource_alloc(resource_read_header_size(FIRST_TABLE_KEY));
    resource_dma_read(addresses, FIRST_TABLE_KEY);
    CLEAR_RESOURCE(PAGE_WORKSPACE->first[buffer]);
    PAGE_WORKSPACE->first[buffer] = resource_load_decompressed(
        addresses[PAGE_WORKSPACE->pages[page].resource_index]);
    if (both) {
        CLEAR_RESOURCE(PAGE_WORKSPACE->first_copy);
        PAGE_WORKSPACE->first_copy = resource_load_decompressed(
            addresses[PAGE_WORKSPACE->pages[page].resource_index]);
    }
    resource_free(addresses);

    addresses = resource_alloc(resource_read_header_size(SECOND_TABLE_KEY));
    resource_dma_read(addresses, SECOND_TABLE_KEY);
    CLEAR_RESOURCE(PAGE_WORKSPACE->second[buffer]);
    PAGE_WORKSPACE->second[buffer] = resource_load_decompressed(
        addresses[PAGE_WORKSPACE->pages[page].resource_index]);
    if (both) {
        if (PAGE_WORKSPACE->second_copy) {
            resource_free(PAGE_WORKSPACE->second_copy);
        }
        PAGE_WORKSPACE->second_copy = resource_load_decompressed(
            addresses[PAGE_WORKSPACE->pages[page].resource_index]);
    }

    PAGE_WORKSPACE->active = buffer;
    resource_free(addresses);
}
