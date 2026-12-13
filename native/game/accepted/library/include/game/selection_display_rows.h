#ifndef OB64_SELECTION_DISPLAY_ROWS_H
#define OB64_SELECTION_DISPLAY_ROWS_H
#include "common/types.h"

typedef struct {
    void *record;
    u8 field04;
    u8 source_index;
    u8 field06;
    u8 flags;
} SelectionDisplayRow;

/* Shared selection state and source records. */
typedef struct {
    union {
        struct {
            u8 field00;
            u8 selected_index;
            u8 field02;
            u8 first_index;
        } bytes;
        struct {
            s16 selected_index;
            u16 first_index;
        } words;
    } indices;
    s16 first_drawn_row;
    s16 last_drawn_row;
    s16 field08;
} SelectionPage;

typedef struct {
    u8 key, index, value, flags;
    u32 field04;
    void *record;
} SelectionUnitRow;

typedef struct {
    void *record;
    u8 source_index;
    u8 field_05;
    u8 marker_flags;
    u8 label_flags;
} SelectionModeThreeRow;

typedef struct {
    u8 pad00[0x5E];
    u8 mode;
    u8 field5F;
    union {
        u8 bytes[0x378];
        SelectionUnitRow units[50];
    } list;
    SelectionModeThreeRow mode_three_rows[64];
    u8 pad5D8[0x1B];
    u8 flag5F3;
    u8 pad5F4;
    u8 field5F5;
    u8 pad5F6[0xE];
    SelectionPage pages[4];
    s16 mode_one_page_offset;
} SelectionState;

extern SelectionState *D_80213778;

s32 stage_map_resolve_selection_line(s8 mode, s32 line, void *pages, void *records, void *unused, void *rows);
u8 stage_map_build_first_pool_display_rows(SelectionDisplayRow *rows, u8 first, u8 count);
u8 stage_map_build_second_pool_display_rows(SelectionDisplayRow *rows, u8 first, u8 count, u8 selected);
u8 stage_map_build_ordered_display_rows(SelectionDisplayRow *rows, u8 first, u8 count);

#endif
