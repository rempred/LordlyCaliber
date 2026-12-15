/*
 * Draw the stage minimap, its border and the camera view outline.
 * Use D_801E8134 for stage bounds, plot site and unit markers and
 * vary the map intensity with the stage clock.
 */
#include "common/types.h"
#include "game/stage_map_camera_pointer.h"
#include "game/combat_draw_commands.h"
#include "game/stage_map_command_data.h"
#include "game/stage_map_draw.h"
#include "game/stage_map_site.h"
#include "game/camera_f63_view.h"

typedef struct {
    void *buffers[2];
    u8 (*matrices)[64];
} MapFrame;

extern MapFrame *g_active_frame_buffers;
extern u16 gCardMatrixCount;
extern u8 D_801F0BA0[], D_801F0B00, D_8018F481, D_801E8240[];
extern void *D_801AB850;
#define D_801AB850 ((MapUnit *)D_801AB850)
extern u16 g_stage_clock_hour, D_801EACB0;
extern u8 g_stage_clock_minute;
extern u8 D_801E8134[];
extern s16 D_801EACA0[], D_801EAC60[][8];
extern u16 D_801E9210[], D_801E9250[];
extern const CombatDrawCommand D_80186BD0[];
extern u16 D_801E91F0[], D_801E9450[];
extern u8 D_801E9C50[], D_801E9FB0[];
extern u8 D_801EA4F0[], D_801EA6B0[];
extern s32 D_801F0BC4[2];
extern struct {
    u8 *images[12];
    u8 pad[2];
    u8 index;
} g_scenario_resource_containers;
extern u8 D_80213783;
extern s32 D_801F1070, D_801F3658;
extern f32 D_801F0D98[4];
extern s32 func_00131948(void), stage_site_find_boss_location(void), func_0005c110(s32 flag);
extern void func_000225d0(void *, f32, f32, f32, f32, f32, f32, f32);
extern void func_000210c0(void *, f32, f32, f32, f32, f32, f32, f32, f32, f32);
extern void guTranslateF(f32[4][4], f32, f32, f32), guMtxF2L(f32[4][4], void *);
extern void func_00113A90(s32, s32, s32, s32, s32, s32, s32, s32);

#define PAIR COMBAT_DRAW_PAIR
#define SYNC() PAIR(0xE7000000, 0)
#define PALETTE(p) \
    { \
        PAIR(0xFD100000, (u32)(p)); \
        PAIR(0xE8000000, 0); \
        PAIR(0xF5000100, 0x07000000); \
        PAIR(0xE6000000, 0); \
        PAIR(0xF0000000, 0x073FC000); \
        SYNC(); \
    }
#define TEXTURE(p, block, tile, size) \
    { \
        PAIR(0xFD500000, (u32)(p)); \
        PAIR(0xF5500000, 0x07000000); \
        PAIR(0xE6000000, 0); \
        PAIR(0xF3000000, block); \
        SYNC(); \
        PAIR(tile, 0); \
        PAIR(0xF2000000, size); \
    }
#define DRAW_STATE() \
    { \
        PAIR(0xDE000000, (u32)D_80186BD0); \
        SYNC(); \
        PAIR(0xE200001C, 0x00504240); \
        PAIR(0xFCFF9BFF, 0xFF34FE7F); \
    }
#define MATRIX(op) PAIR(op, (u32)g_active_frame_buffers->matrices[gCardMatrixCount++] - 0x80000000)
#define NONNEGATIVE(v) ((v) > 0 ? (v) : 0)
#define SCISSOR_MIN(v) ((v) < 0 ? 0 : FIX12(v))
#define SCISSOR_MAX(v, limit) ((v) == (limit) ? ((limit) - 1) * 4 : FIX12(v))
#define FIX12(v) (((u32)(s32)((v) * 4.0f)) & 0xFFF)
#define RECT_XY(x, y) (((((u32)(x) * 4) & 0xFFF) << 12) | (((u32)(y) * 4) & 0xFFF))
#define RECT(x0, y0, x1, y1) \
    { \
        SYNC(); \
        PAIR(0xE4000000 | ((((u32)(x1) * 4) & 0xFFF) << 12) | (((u32)(y1) * 4) & 0xFFF), RECT_XY(x0, y0)); \
        PAIR(0xE1000000, 0); \
        PAIR(0xF1000000, 0); \
        SYNC(); \
    }
#define MAP_X(x) ((((x) - D_801F0D98[0]) * 64.0f) / (D_801F0D98[2] - D_801F0D98[0]))
#define MAP_Y(z) ((((z) - D_801F0D98[1]) * 64.0f) / (D_801F0D98[3] - D_801F0D98[1]))

void func_00115440(void)
{
    struct {
        f32 matrix[4][4];
        f32 view_offsets[4];
        f32 site_position[4], unit_position[4];
    } local;
    u8 highlight_alpha;
    s32 left, right, top, bottom, horizontal_tiles, vertical_tiles;
    s32 tile_x, index, view_right, view_bottom, minutes, texture_column;
    f32 day_fraction, offset_x, offset_y, center_x, center_y;
    u8 map_alpha;
    u16 flags;
    u8 outline_alpha, selected_site, unit_alpha;
    MapUnit *unit;
    s32 view_left, view_top;
    f32 focus_x, focus_y;
    s32 stage_left, stage_top;
    s32 unit_x, unit_y;
    s32 offset_row, offset_index, border_texture_x, texture_shift;
    u8 target_offset;

    D_801F0B00 = 0;
    for (index = 0; index < 4; index++) {
        offset_row = D_801AB850->squad_index + D_8018F481 * 3;
        offset_index = offset_row * 4 + index;
        target_offset = D_801E8240[offset_index];
        if (D_801F0BA0[index] != target_offset) {
            D_801F0BA0[index] += (target_offset - D_801F0BA0[index] > 0) ? 1 : -1;
        }
        local.view_offsets[index] = D_801F0BA0[index] * 1.5f * (index < 2 ? -1.0f : 1.0f) / 4.0f;
    }

    /* The palette intensity follows the clock in two twelve-hour ramps. */
    minutes = g_stage_clock_hour * 60 + g_stage_clock_minute;
    day_fraction = minutes <= 720 ? minutes / 720.0f : (1440 - minutes) / 720.0f;
    if (func_00131948())
        map_alpha = day_fraction * 100.0f + 120.0f;
    else
        map_alpha = day_fraction * 80.0f + 100.0f;
    if (D_801EACB0 & 0x8000) {
        if ((D_801EACB0 & 255) < 25)
            D_801EACB0 = 0;
        else
            D_801EACB0 -= 25;
    } else {
        if ((D_801EACB0 & 255) > 230)
            D_801EACB0 = 0x80FF;
        else
            D_801EACB0 += 25;
    }
    func_000225d0(g_active_frame_buffers->matrices[gCardMatrixCount], -160, 160, -120, 120, 1, 2000, 1);
    MATRIX(0xDA380007);
    func_000210c0(g_active_frame_buffers->matrices[gCardMatrixCount], 160, 120, 60, 160, 120, 0, 0, 1, 0);
    MATRIX(0xDA380005);
    PAIR(0xDC080008, (u32)D_801EACA0);
    SYNC();
    SYNC();
    PAIR(0xE3000A01, 0);
    SYNC();
    PAIR(0xD7000002, 0x80008000);
    PAIR(0xD9C0F9FB, 0);
    PAIR(0xD9FFFFFF, 0x00200404);
    SYNC();
    PAIR(0xE200001C, 0x00504240);
    PAIR(0xFCFF9BFF, 0xFF34FE7F);
    PAIR(0xFB000000, map_alpha & 255);
    PAIR(0xE3001001, 0x8000);
    if (D_8018F481 == 13 && func_0005c110(14)) {
        PALETTE(D_801E9250);
    } else if (D_8018F481 == 17 && func_0005c110(15)) {
        PALETTE(D_801E9250);
    } else {
        PALETTE(D_801E9210);
    }
    PAIR(0xE3001402, 0xC00);
    PAIR(0xE3001201, 0x2000);

    /* Stage bounds determine the scissor and the positions of the 32 map strips. */
    center_x = D_801F0BC4[0] + 48;
    center_y = 192 - D_801F0BC4[1];
    offset_x = (D_801E8134[D_8018F481 * 4 + 0] - 2) / 4.0f * 1.5f;
    offset_y = ((253 - D_801E8134[D_8018F481 * 4 + 3]) / 4) * 1.5f;
    left = D_801F0BC4[0];
    stage_left = D_801E8134[D_8018F481 * 4 + 0] - 4;
    stage_top = D_801E8134[D_8018F481 * 4 + 3] - 251;
    right = left + ((D_801E8134[D_8018F481 * 4 + 2] - (stage_left)) / 4.0f) * 1.5f;
    top = D_801F0BC4[1] + ((D_801E8134[D_8018F481 * 4 + 1] - (stage_top)) / 4.0f) * 1.5f;
    bottom = D_801F0BC4[1] + 96.0f;
    if (left < 0)
        left = 0;
    SYNC();
    {
        CombatDrawCommand *cmd = g_display_list_cursor++;
        cmd->first = 0xED000000 | (SCISSOR_MIN(NONNEGATIVE(left)) << 12) | SCISSOR_MIN(top);
        cmd->second = (SCISSOR_MAX(NONNEGATIVE(right), 320) << 12) | SCISSOR_MAX(bottom, 240);
    }
    SYNC();
    for (index = 0; index < 32; index++) {
        TEXTURE(g_scenario_resource_containers.images[g_scenario_resource_containers.index] + index * 2048, 0x073FF040, 0xF5484000, 0x003FC01C);
        guTranslateF(local.matrix, center_x - offset_x, center_y - (index * 3.0f + offset_y), 0);
        guMtxF2L(local.matrix, g_active_frame_buffers->matrices[gCardMatrixCount]);
        MATRIX(0xDA380003);
        PAIR(0x01004008, (u32)D_801EAC60);
        PAIR(0x06000204, 0x406);
        SYNC();
    }

    /* Draw the location symbols, the view outline, and the unit markers. */
    if (D_80213783)
        highlight_alpha = D_801EACB0 & 0x8000 ? 0 : 255;
    else
        highlight_alpha = 0;
    DRAW_STATE();
    PAIR(0xE3001001, 0x8000);
    PALETTE(D_801E91F0);
    PAIR(0xE3001402, 0xC00);
    PAIR(0xE3001201, 0x2000);
    TEXTURE(D_801E9C50, 0x0705F200, 0xF5480800, 0x7C014);
    {
        s32 selected_location;
        s32 site_y;
        selected_location = stage_site_find_boss_location();
        for (index = 0; index < D_801F1070; index++) {
            flags = D_801951B0[index].flags;
            if ((D_80213783 & 0x80) && (D_80213783 & 63) == index) {
                PAIR(0xFB000000, highlight_alpha);
            } else {
                PAIR(0xFB000000, 255);
            }
            func_0012EA80(index, local.site_position);
            tile_x = MAP_X(local.site_position[0]);
            site_y = MAP_Y(local.site_position[2]);
            tile_x = (D_801F0BC4[0] - offset_x) + tile_x * 1.5f;
            site_y = (D_801F0BC4[1] + offset_y) + site_y * 1.5f;
            if (index == selected_location) {
                if (func_0005c110(17))
                    texture_column = 0;
                else if (D_8018F481 == 2 && !func_0005c110(0))
                    texture_column = flags & 2 ? 12 : 24;
                else
                    texture_column = flags & 2 ? 0 : 6;
            } else if (flags & 16)
                texture_column = 0;
            else if (flags & 2)
                texture_column = ((u32)(D_8018F481 - 45) < 2 ? ((u32)(index - 5) < 2 ? 0 : 12) : 12);
            else if (flags & 4)
                texture_column = (u32)(D_8018F481 - 45) < 2 && (u32)(index - 5) < 2 ? 6 : 18;
            else
                texture_column = 24;
            func_00113A90(tile_x - 2, site_y - 2, tile_x + 4, site_y + 4, texture_column, 0, 5, 5);
        }
    }
    PAIR(0xFCFFFFFF, 0xFFFDF6FB);
    focus_x = MAP_X(D_8018F58C->at[0]);
    focus_y = MAP_Y(D_8018F58C->at[2]);
    focus_x = (D_801F0BC4[0] - offset_x) + focus_x * 1.5f;
    focus_y = (D_801F0BC4[1] + offset_y) + focus_y * 1.5f;
    outline_alpha = (u8)D_801EACB0;
    if (focus_x >= 0) {
        if (outline_alpha < 200)
            outline_alpha += 55;
        else
            outline_alpha = 255;
        view_left = focus_x + local.view_offsets[0];
        view_top = focus_y + local.view_offsets[1];
        view_right = focus_x + local.view_offsets[2];
        view_bottom = focus_y + local.view_offsets[3];
        if (view_top < top)
            view_top = top;
        if (view_bottom > bottom)
            view_bottom = bottom;
        if (view_left < left)
            view_left = left;
        if (view_right > right)
            view_right = right;
        PAIR(0xFA000000, 0x68FFF300 | outline_alpha);
        RECT(view_left, view_top, view_right, view_top + 1);
        RECT(view_left, view_top, view_left + 1, view_bottom);
        RECT(view_right - 1, view_top, view_right, view_bottom);
        RECT(view_left, view_bottom - 1, view_right, view_bottom);
        SYNC();
    }
    selected_site = 255;
    if (D_80213783 & 0x40) {
        unit = g_map_unit_ptrs[D_80213783 & 63];
        if (unit->location != -1)
            selected_site = unit->location;
    }
    for (index = 0; index < 50; index++) {
        unit = g_map_unit_ptrs[index];
        if ((unit->flags & 0x31) != 0x31)
            continue;
        if (D_80213783 & 0xC0) {
            if ((D_80213783 & 63) == index && (D_80213783 & 64))
                unit_alpha = highlight_alpha;
            else
                unit_alpha = unit->location == selected_site ? 0 : 255;
        } else
            unit_alpha = outline_alpha;
        if (!(unit->flags & 8)) {
            PAIR(0xFA000000, 0xFF000000 | unit_alpha);
        } else if (D_801F3658 == index) {
            PAIR(0xFA000000, 0x9600FF00 | unit_alpha);
        } else {
            PAIR(0xFA000000, 0xFF00 | unit_alpha);
        }
        if (unit->location != -1) {
            func_0012EA80(unit->location, local.unit_position);
            unit_x = MAP_X(local.unit_position[0]);
            unit_y = MAP_Y(local.unit_position[2]);
        } else {
            unit_x = unit->map_cell % 64;
            unit_y = unit->map_cell / 64;
        }
        unit_x = unit_x * 1.5f + D_801F0BC4[0] - offset_x;
        unit_y = unit_y * 1.5f + D_801F0BC4[1] + offset_y;
        if (unit_x >= 0) {
            RECT(unit_x, unit_y, unit_x + 2, unit_y + 2);
            SYNC();
        }
    }
    SYNC();
    PAIR(0xED000000, 0x004FC3BC);
    SYNC();

    /* Tile the frame around the map after restoring the full-screen scissor. */
    left = D_801F0BC4[0];
    horizontal_tiles = right - left - 32;
    if (horizontal_tiles < 0)
        horizontal_tiles = 1;
    else
        horizontal_tiles = (horizontal_tiles / 8) + 1;
    vertical_tiles = bottom - top - 32;
    if (vertical_tiles < 0)
        vertical_tiles = 1;
    else
        vertical_tiles = (vertical_tiles / 8) + 1;
    DRAW_STATE();
    PAIR(0xFB000000, 255);
    PAIR(0xE3001001, 0x8000);
    PALETTE(D_801E9450);
    PAIR(0xE3001402, 0xC00);
    PAIR(0xE3001201, 0x2000);
    TEXTURE(D_801E9FB0, 0x0729F125, 0xF5480E00, 0xDC05C);
    for (tile_x = 0; tile_x < horizontal_tiles; tile_x++)
        func_00113A90(left + ((tile_x + 2) * 8), top - 8, left + ((tile_x + 3) * 8), top + 15, 24, 0, 5, 5);
    func_00113A90(left - 8, top - 8, left + 16, top + 16, 0, 0, 5, 5);
    func_00113A90(right - 16, top - 8, right + 8, top + 16, 32, 0, 5, 5);
    TEXTURE(D_801EA4F0, 0x070DF125, 0xF5480E00, 0xDC01C);
    for (tile_x = 0; tile_x < vertical_tiles; tile_x++)
        func_00113A90(left - 8, top + ((tile_x + 2) * 8), left + 16, top + ((tile_x + 3) * 8), 0, 0, 5, 5);
    /* The right border advances its lower endpoint by eight pixels per tile. */
    tile_x = 0;
    if (tile_x < vertical_tiles) {
        border_texture_x = 32;
        texture_shift = 5;
        index = 24;
        do {
            func_00113A90(right - 16, top + ((tile_x + 2) * 8), right + 8, top + index, border_texture_x, 0,
                          texture_shift, texture_shift);
            index += 8;
            tile_x++;
        } while (tile_x < vertical_tiles);
    }
    TEXTURE(D_801EA6B0, 0x0729F125, 0xF5480E00, 0xDC05C);
    for (tile_x = 0; tile_x < horizontal_tiles; tile_x++)
        func_00113A90(left + ((tile_x + 2) * 8), bottom - 16, left + ((tile_x + 3) * 8), bottom + 8, 24, 0, 5,
                      5);
    func_00113A90(left - 8, bottom - 16, left + 16, bottom + 8, 0, 0, 5, 5);
    func_00113A90(right - 16, bottom - 16, right + 8, bottom + 8, 32, 0, 5, 5);
}
