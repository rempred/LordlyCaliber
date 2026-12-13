#ifndef GAME_DIALOG134_H
#define GAME_DIALOG134_H
#include "game/panel_constructor.h"
typedef struct {
    s32 id;
    s32 unk04;
    s32 lines;
    s32 x2;
    s32 y2;
    s32 w2;
    s32 h2;
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    Panel *win;
    Panel *win2;
    u8 *text;
    void *a;
    void *b;
    void *c;
    signed char *opt0;
    signed char *opt1;
    s32 lenA;
    s32 lenB;
    s32 lenC;
    s32 len0;
    s32 len1;
    u8 sel;
    u8 d;
} Dialog134;
extern Dialog134 D_801ED540;
void stage_map_layout_dialog(Dialog134 *dialog);
void stage_map_draw_dialog_text(Panel *panel, s32 index);
void stage_map_draw_dialog_choices(Panel *panel, s32 index);
int stage_map_update_message_dialog(int id, void *a, void *b, void *c, int d, int x2);
int stage_map_update_choice_dialog(int id, void *a, void *b, void *c, int sel, int d, int x2);
#endif
