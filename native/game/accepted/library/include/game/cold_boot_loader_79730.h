#ifndef OB64_GAME_COLD_BOOT_LOADER_79730_H
#define OB64_GAME_COLD_BOOT_LOADER_79730_H

#include "common/types.h"
#include "game/sprite_sequence.h"

typedef struct {
    s16 selection;
    u16 first, visible, last;
} LoaderSelection;

typedef struct {
    s8 pair, reverse, step;
    u8 visible;
    u8 active;
} Loader79730Path;

typedef struct {
    u8 squad;
    u8 pad01[3];
    s32 value;
} Loader79730SquadValue;

typedef struct {
    void *buffer00;
    u8 *buffer04;
    void *buffer08;
    void *buffer0C;
    void *buffer10;
    void *buffer14;
    void *buffer18;
    void *buffer1C;
    void *buffer20;
    void *buffer24;
    void *buffer28;
    void *buffer2C;
    void *palette;
    void *buffer34;
    void *buffer38;
    void *buffer3C;
    s32 x, y;
    float dx, dy;
    u8 field50, pad51;
    s16 offsetX, offsetY;
    u8 pad56[2];
    float speed;
    s16 referenceX, referenceY;
    s16 pathX[16], pathY[16];
    u8 fieldA0, route[64];
    u8 fieldE1, fieldE2, fieldE3, fieldE4, fade, fieldE6, padE7;
    float stepX, stepY;
    u8 padF0[24];
    u32 frame;
    s32 timer;
    struct {s16 phase, arg0, arg1;} history[30];
    s16 phase;
    s16 radiusScale;
    s16 field1C8, depth;
    u8 count, pad1CD;
    u16 selection;
    u8 choices[7];
    u8 pad1D7;
    s16 field1D8;
    s16 pathIndex;
    u8 direction;
    u8 nodes[40];
    u8 pad205[0x103];
    s16 saveRowIndex;
    u16 saveFirst, saveVisible, saveLast;
    u8 pad310[2];
    Loader79730Path path;
    u8 pad317;
    u16 squadCount;
    s16 field31A, field31C, field31E, lastSquad;
    u8 pad322[2];
    Loader79730SquadValue squads[30];
    s16 cursor;
    u16 first, visibleRows, totalRows;
    u8 pad41C[4];
    struct LoaderSaveRowTag *saveRows[2];
    u8 alpha;
    s8 alphaStep;
    u8 pad42A[2];
    SpriteSequence frames[2];
    u8 pad44C[32];
    u16 result;
} Loader79730State;

typedef struct {
    s16 x, y;
    void *text;
} Loader79730Node;

typedef struct {
    u16 width, height;
    s16 s, t;
} Loader79730Tile;

/*
 * Six four byte entries per region. value supplies the ordinary template number and field3
 * is copied at purchase. The price factor is read separately at byte 2.
 */
typedef struct {
    u16 value;
    u8 field2, field3;
} LoaderOptionValue;

extern LoaderOptionValue D_801A7AE0[][6];
extern Loader79730Node D_801A7510[];
extern Loader79730Tile D_801A6FB8[];
extern Loader79730State *D_80197AF8;
extern u8 *D_80193A8C;

void world_map_load_paletted_tile(void *palette, void *image, u16 width, u16 height, u16 index);
void world_map_draw_tile(s32 x, s32 y, u16 index);
void world_map_draw_small_digits(s32 x, s32 y, s32 number, s32 digits);
void world_map_draw_font_glyph(s32 x, s32 y, s32 c);
void world_map_blend_exit_pixel(u16 *dst, const u16 *src);
s8 world_map_find_signed_path(u8 first, u8 second);

void world_map_draw_menu_digits(s32 x, s32 y, s32 number, s32 digits);
void func_0007dc00(u32 highBit);
void world_map_init(void);

void world_map_draw_calendar_date(s32 x, s32 y);
void world_map_draw_node_label(s32 x, s32 y);
void world_map_draw_traveler(s32 x, s32 y);
void world_map_draw_nodes_and_markers(s32 left, s32 top);
void world_map_draw_paths(s32 x, s32 y);
void func_00082924(void);
void func_0007FFAC(void);

s32 world_map_update(void);
s32 world_map_update_list_selection(LoaderSelection *list);

#endif
