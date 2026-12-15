#ifndef OB64_GAME_STAGE_MAP_DRAW_H
#define OB64_GAME_STAGE_MAP_DRAW_H

typedef struct { void *frame, *palette; } PanelImages;
typedef struct { void *palette; } PaletteSlot;
extern void *D_801EB288;
extern void *D_801EB28C;

void func_00115440(void);

struct Panel;
void stage_map_handle_route_cursor_selection(void);
void stage_map_apply_route_list_selection(int *pending);
void func_00104E34(void);
void func_00110160(float x, float y);
void stage_map_draw_item_panel(struct Panel *panel, int slot);
void stage_map_load_texture(unsigned int key, int group, int index);
void stage_map_setup_texture_palette(unsigned char *image);

/* This map projection writes three coordinates and returns a status word. */
int func_000f7604(int map, void *view, float x, float y, float *point);

#endif
