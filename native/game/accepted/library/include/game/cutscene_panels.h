#ifndef OB64_GAME_CUTSCENE_PANELS_H
#define OB64_GAME_CUTSCENE_PANELS_H

#include "common/types.h"
#include "game/combat_draw.h"
#include "game/cutscene_scene.h"

typedef struct PanelParameters {
    u16 *field00;
    u8 *field04;
    void *field08;
    void *field0C;
    void *field10;
    void *field14;
    u16 field18;
    u16 field1A;
    u16 field1C;
    u8 pad1E[2];
    u16 field20;
    u16 field22;
    u8 field24[0x40];
    u8 field64;
    u8 field65;
    u8 field66;
    u8 field67;
} PanelParameters;

typedef struct PanelContent {
    u8 text[0x500];
    u8 pad500[0x30];
    u8 *rows[48];
    u8 field5F0;
    u8 field5F1;
    u8 field5F2;
    u8 field5F3;
    u8 field5F4;
    u8 field5F5;
    u8 field5F6;
    u8 field5F7;
    u8 pad5F8[4];
    u8 field5FC;
    u8 field5FD;
    u8 field5FE;
    u8 pad5FF;
    s32 key;
} PanelContent;

typedef struct Panel {
    struct Panel *link00;
    struct Panel *link04;
    u8 pad08[0xC];
    u8 flags;
    u8 pad15;
    u16 field16;
    s16 field18;
    u8 pad1A[4];
    s16 field1E;
    u8 pad20[2];
    u8 field22;
    u8 field23;
    s8 field24;
    u8 field25;
    u16 field26;
    s16 field28;
    u8 pad2A[2];
    s32 field2C;
    s32 field30;
    s32 field34;
    s32 field38;
    s32 field3C;
    s32 field40;
    s32 field44;
    s32 field48;
    s32 field4C;
    s32 field50;
    s32 field54;
    s32 field58;
    u8 pad5C[0x34];
    CombatDrawVertex vertices[4]; /* +0x90..0xCF */
    PanelContent *content;
    u8 padD4[0x14];
} Panel;

/* The list head is its own 0xD8 allocation; +0 is a count, not a
 * previous-panel pointer. Each inserted 0xE8 Panel has ordinary prev/next links.
 * Unobserved head fields include the matrices and resource addresses. */
typedef struct PanelList {
    u16 count;
    u8 pad02[2];
    Panel *link04;
    u8 pad08[0xC8];
    u16 fieldD0;
    u8 fieldD2;
    u8 padD3;
    u32 fieldD4;
} PanelList;

typedef struct PanelSlot {
    s32 key;
    void *field04;
    void *field08;
    Panel *panel;
    void *field10;
    s16 status;
    u8 pad16[2];
} PanelSlot;

typedef struct PanelSubject {
    u8 pad00[0x2C];
    s16 field2C;
} PanelSubject;

typedef struct PanelPositionState {
    PanelSubject *subjects[0x23C / 4];
    u8 field23C;
    u8 field23D;
    u8 field23E;
    u8 position;
} PanelPositionState;

extern PanelParameters *g_cutscene_panel_params;
extern PanelList *g_panel_list;
extern PanelPositionState *g_cutscene_panel_position_state;

typedef void (*PanelCallback)(Panel *, s32);

void func_0004a150(u16 id, s32 x0, s32 y0, s32 x1, s32 y1);
Panel *panel_find_by_id(u16 id);
Panel *func_0005526c(u16 id);
Panel *panel_list_get_tail(void);
void panel_destroy(Panel *panel);
void func_00052484(Panel *panel, s32 index);
void func_000535d0(void *window, u8 firstRow, u8 visibleRows, u8 lastRow,
                   s32 x, s32 top, s32 bottom);
void panel_list_draw(void);
void func_0005a0f4(void);
void panel_set_rect_vertices(Panel *panel, s16 x0, s16 y0, s16 x1, s16 y1);
void D_80180B1C(Panel *panel, s16 x0, s16 y0, s16 x1, s16 y1);

void cutscene_panel_open(s32 slot, s32 preset);
void cutscene_panel_free_slot(s32 slot);
s32 cutscene_panel_get_status(s32 slot);
PanelContent *cutscene_panel_load_content(Panel *panel, s32 key);
PanelContent *cutscene_panel_load_section(Panel *panel, s32 section);
void cutscene_panel_draw_framed_text(Panel *panel, s32 index);
void cutscene_panel_draw_choices(Panel *panel, s32 index);

void cutscene_panel_scene_slot_init(s32 slot);
void cutscene_panel_scene_slot_update(s32 slot);
void cutscene_panel_scene_slot_draw(s32 slot);
void cutscene_panel_scene_slot_exit(s32 slot);

void cutscene_panel_scene_init(void);
void cutscene_panel_scene_draw(void);
void cutscene_panel_scene_cleanup(void);

void cutscene_panel_draw_header_strip(u8 mode, Panel *panel);
s16 cutscene_panel_format_event_lines(PanelContent *content, s32 line, PanelSlot *slot);
u8 cutscene_panel_expand_and_wrap_text(u8 mode, u8 *data, s16 id);

#endif
