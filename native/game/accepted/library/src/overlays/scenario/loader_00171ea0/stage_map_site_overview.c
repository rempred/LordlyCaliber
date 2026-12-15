/*
 * Stage opening and repeat site overview
 *
 * D_801F0DE0 selects map state 0x1A. D_80214F64 advances the overview within it.
 * MapZoom and CamF63 set the starting view, then camera actions move between the first
 * target and HQ. The repeat entry reuses the messages without the opening lighting
 * change.
 *
 * Keep stage_map_get_site_overview_target and stage_map_show_site_overview_message in
 * sync when moving a site. Descriptor 18 also waits for phases 2 and 4 in
 * func_001C4E94, using script operands 0 and 1 respectively.
 */

#include "common/types.h"
#include "game/stage_map_camera_pointer.h"
#include "game/dialogue_inserts.h"
#include "game/boot_command_stream.h"
#include "game/boot_euler_matrix.h"
#include "game/camera_f63_view.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/dialog134.h"
#include "game/map_unit.h"
#include "game/scenario_loader_171ea0.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_lighting.h"
#include "game/stage_map_site.h"
#include "game/stage_site.h"

typedef struct {
    u8 pad00[4], level, pad05[0xB];
    float angle, speed;
} MapZoom;

extern u8 D_8018F550;
extern u8 D_8018F551;
extern u8 D_8018F552;

/* === Overview state === */

static s32 D_8021AFC0;
static s32 D_8021AFC4;
static void *D_8021AFC8;
static void *D_8021AFCC;
/* Saved lighting values followed by their two integer and three color steps. */
static s32 D_8021AFD0;
static s32 D_8021AFD4;
static u8 D_8021AFD8;
static u8 D_8021AFD9;
static u8 D_8021AFDA;
static s32 D_8021AFDC;
static s32 D_8021AFE0;
static s8 D_8021AFE4;
static s8 D_8021AFE5;
static s8 D_8021AFE6;
/*
 * Strip alpha, second image alpha or delay, message without a site panel, repeat entry
 * and the mode byte used for the final stage 2 move.
 */
static u8 D_8021AFE7;
static u8 D_8021AFE8;
static u8 D_8021AFE9;
static u8 D_8021AFEA;
static u8 D_8021AFEB;

extern s32 D_8018F548;
extern s32 D_8018F54C;
extern s32 D_801F0DE0;
extern s32 D_801F0DE8;
extern s32 D_80214F64;
extern float D_8018F574[];
extern void *D_801AB850;
#define D_801AB850 ((MapZoom *)D_801AB850)
extern float D_8018F570;
extern float D_8018F578;
extern float D_8018F580;
extern float D_8018F584;
extern float D_8018F588;
extern u8 D_80197AE6;
extern u8 D_801F1038;
extern u8 D_8018F481;

static const u8 sOverviewTextPadding[8] = { 0 };

/* D_8021AC24 supplies the help text to the panel constructor. */
static char sOverviewHelp[] =
    "When you move the cursor on the unit\x81\x97"
    "icon and press the A Button,\x81\x97"
    "the unit command is displayed.\x81\x97"
    "Use this to give orders to the unit.\x81\x97"
    "The main command is displayed when\x81\x97"
    "you press the R Button. With this,\x81\x97"
    "you can organize and dispatch units\x81\x97"
    "located in the headquarters.\x81\x97"
    "Each command has an accompanying\x81\x97"
    "online explanatory statement called\x81\x97"
    "Help Message. To view, select\x81\x97"
    "the command and press START.";

static u8 D_8021AC18 = 0;
static s32 D_8021AC1C = 0;
static Panel *D_8021AC20 = 0;
static char *D_8021AC24 = sOverviewHelp;
static s32 D_8021AC28 = 0;
static u8 D_8021AC2C = 0;

extern s32 D_801F3658;
extern u8 D_80214E84;
extern u8 D_801F365D;
extern u8 D_801F0FE0;
extern u8 D_801F0E0C;

extern u16 *D_800C4BDC;
extern u16 *D_801F0CA0;
extern u8 D_80193BF8[];
extern s32 D_801F1070;
extern const CombatDrawCommand D_80186BD0[];
extern float *D_801F0D28;
extern u8 D_801974E0;
extern u8 D_801974F9;

s32 stage_is_id_3f_to_42(void);
s32 func_0005c110(s32 flag);
void stage_update_day_night_class_forms(s32 mode);
void stage_site_dispatch_with_owner_faction(s32 site);
void func_00052284(Panel *panel);
void func_0005c090(s32 flag, s32 value);
void func_0015DF10(u32 value);
s32 func_00131660(void);
Panel *func_00054f10(void *, u16, s16, s16, s16, s16, s16, s16, s16, s16);
int stage_site_find_boss_location(void);

/* === Initial camera and lighting === */

/*
 * Compute the difference as signed bytes. When division truncates to zero, choose a
 * unit step by comparing the unsigned values.
 */
#define COLOR_STEP(step, target, current, frames) { \
    s8 to = *(s8 *)&(target); \
    s8 from = *(s8 *)&(current); \
    (step) = (to - from) / (frames); \
    if ((u8)to != (u8)from && !(step)) { \
        if ((u8)from < (u8)to) (step) = 1; \
        else (step) = -1; \
    } \
}

/*
 * Set the opening camera, prepare the lighting ramp and update class forms. A skipped
 * overview restores the five lighting values and returns before loading either strip
 * or clearing the moving flags.
 */
void func_00173D50(void)
{
    float position[3], radians, radius, horizontal_radius;
    CamF63 *camera;
    s32 index, site;

    /*
     * On stages 0x3F through 0x42, values 2 and 3 select site 1, and 4 through 8
     * select site 3. Site -1 asks for the first HQ.
     */
    if (stage_is_id_3f_to_42() && D_80197AE6 != 1) {
        s32 current = D_80197AE6;
        if (current == 2) site = 1;
        else if (current == 3) site = 1;
        else if (current == 4) site = 3;
        else if (current == 5) site = 3;
        else if (current == 6) site = 3;
        else if (current == 7) site = 3;
        else site = current == 8 ? 3 : -1;
    } else {
        site = -1;
    }

    func_0012EA80(site, position);
    D_8018F58C->at[0] = position[0];
    D_8018F58C->at[1] = position[1];
    D_8018F58C->at[2] = position[2];
    D_801AB850->level = 2;
    /* Keep both zoom stores ahead of the field-of-view loads. */
    *(volatile float *)&D_801AB850->angle = D_8018F574[0];
    *(volatile float *)&D_801AB850->speed = 0;
    camera = D_8018F58C;
    {
        float angle = D_801AB850->angle;
        float lower = D_8018F570;
        /* Interpolate field of view between the two angle limits. They must differ. */
        camera->fov = D_8018F584 + (D_8018F588 - D_8018F584) *
            (angle - lower) / (D_8018F574[0] - lower);
    }
    /* Convert degrees to radians. Only the vertical offset uses D_8018F580. */
    radians = D_801AB850->angle / 360.0f * 6.2831855f;
    {
        float cosine = func_00020bf0(radians);
        radius = D_8018F578;
        horizontal_radius = radius * D_8018F580;
        camera->eye[2] = camera->at[2] + radius * cosine;
    }
    camera = D_8018F58C;
    camera->eye[1] = camera->at[1] + horizontal_radius * sinf(radians);
    D_8018F58C->eye[0] = D_8018F58C->at[0];
    D_8021AC1C = 0;
    /* Retail ROM at 0x00173EF4 omits  when calling stage_map_update_time_of_day_lighting (config/c-interface-retail-calls.json). */
    /* This cast supplies no explicit update_flags value. */
    ((void (*)(void))stage_map_update_time_of_day_lighting)();

    /*
     * Save the lighting targets before setting the opening values (640, 200) and RGB
     * (10, 10, 10).
     */
    D_8021AFD0 = D_8018F548;
    D_8021AFD4 = D_8018F54C;
    D_8021AFD8 = D_8018F550;
    D_8021AFD9 = D_8018F551;
    D_8021AFDA = D_8018F552;
    D_8018F550 = 10;
    D_8018F551 = 10;
    D_8018F552 = 10;
    D_8018F548 = 640;
    D_8018F54C = 200;
    /* Truncate the difference over 30 steps, forcing progress for a small gap. */
    D_8021AFDC = (D_8021AFD0 - D_8018F548) / 30;
    if (D_8021AFD0 != D_8018F548 && !D_8021AFDC) {
        if (D_8021AFD0 > D_8018F548) D_8021AFDC = 1;
        else D_8021AFDC = -1;
    }
    D_8021AFE0 = (D_8021AFD4 - D_8018F54C) / 30;
    if (D_8021AFD4 != D_8018F54C && !D_8021AFE0) {
        if (D_8021AFD4 > D_8018F54C) D_8021AFE0 = 1;
        else D_8021AFE0 = -1;
    }
    /* Red uses a divisor of 40 while green and blue use 30. */
    COLOR_STEP(D_8021AFE4, D_8021AFD8, D_8018F550, 40);
    COLOR_STEP(D_8021AFE5, D_8021AFD9, D_8018F551, 30);
    COLOR_STEP(D_8021AFE6, D_8021AFDA, D_8018F552, 30);

    /*
     * Mode 2 checks the stage clock even if the overview will be skipped. Hours 6
     * through 17 map secondary classes 0x60 to 0x5F and 0x2B to 0x2C. The other hours
     * reverse both pairs in stage_update_day_night_class_forms.
     */
    stage_update_day_night_class_forms(2);
    /*
     * Skip for stage bit 0x11 or stage ID 0x3F or 0x40. The special camera placement
     * also covers 0x41 and 0x42.
     */
    if (func_0005c110(17) || (u32)(D_8018F481 - 63) < 2) {
        D_8018F548 = D_8021AFD0;
        D_8018F54C = D_8021AFD4;
        D_8018F550 = D_8021AFD8;
        D_8018F551 = D_8021AFD9;
        D_8018F552 = D_8021AFDA;
        return;
    }

    D_801F0DE0 = 26;
    D_801F0DE8 = -1;
    D_8021AFC8 = boot_command_stream_dispatch(0x0218E9B4, 25, -3, 1);
    D_8021AFCC = boot_command_stream_dispatch(0x0218E9B4, 25, -3, 4);
    D_8021AFE7 = 0;
    stage_map_reset_site_overview_delay();
    D_80214F64 = 0;
    D_8021AFE9 = 0;
    D_8021AFEA = 0;
    D_8021AFEB = D_801F1038;

    /* Both entry paths clear the moving bit across the active unit range. */
    for (index = 0; index < *(const s32 *)&g_map_unit_active_count; ++index) {
        MapUnit *unit = g_map_unit_ptrs[index];
        if (unit->flags & MAP_UNIT_FLAG_MOVING) {
            unit->flags &= ~MAP_UNIT_FLAG_MOVING;
        }
    }
}

/*
 * Restart with the current lighting and no initial wait. D_8021AFEA selects the menu
 * return and skips phase 8. The low byte of mode independently controls whether stage
 * 2 can finish with a camera move to site 7.
 */
void stage_map_restart_site_overview(int mode)
{
    s32 index;
    D_801F0DE0 = 26;
    D_801F0DE8 = -1;
    D_8021AFC8 = boot_command_stream_dispatch(0x0218e9b4, 25, -3, 1);
    D_8021AFCC = boot_command_stream_dispatch(0x0218e9b4, 25, -3, 4);
    D_8021AFE7 = 0;
    D_8021AFD0 = D_8018F548;
    D_8021AFD4 = D_8018F54C;
    D_8021AFD8 = D_8018F550;
    D_8021AFD9 = D_8018F551;
    D_8021AFDA = D_8018F552;
    D_8021AFDC = 0;
    D_8021AFE0 = 0;
    COLOR_STEP(D_8021AFE4, D_8021AFD8, D_8018F550, 40);
    COLOR_STEP(D_8021AFE5, D_8021AFD9, D_8018F551, 30);
    COLOR_STEP(D_8021AFE6, D_8021AFDA, D_8018F552, 30);
    stage_map_reset_site_overview_delay();
    /* Phase 0 tests for exactly 2, so the first poll can start the move. */
    D_8021AFC0 = 2;
    D_80214F64 = 0;
    D_8021AFE9 = 0;
    D_8021AFEA = 1;
    D_8021AFEB = mode;
    /* One count load supplies the entry check and the entire unit scan. */
    for (index = 0; index < *(const s32 *)&g_map_unit_active_count; ++index) {
        MapUnit *unit = g_map_unit_ptrs[index];
        if (unit->flags & MAP_UNIT_FLAG_MOVING) {
            unit->flags &= ~MAP_UNIT_FLAG_MOVING;
        }
    }
}

#undef COLOR_STEP

/* === Camera moves and message sequence === */

#define PRESSED() ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1]))
#define SHOW(id, first, count, width) { \
    args[0] = (first); \
    args[1] = D_8018F504; \
    args[2] = D_8018F508; \
    stage_map_update_message_dialog(id, args[0], args[1], args[2], count, width); \
}
/*
 * Count a field as complete at equality for a nonnegative step. A negative step must
 * pass below the target before it clamps.
 */
#define ADVANCE(current, step, target) { \
    current += step; \
    if ((step) >= 0) { \
        if ((current) >= (target)) { \
            (current) = (target); \
            ++D_8021AC28; \
        } \
    } \
    else if ((current) < (target)) { \
        (current) = (target); \
        ++D_8021AC28; \
    } \
}

/*
 * Advance from the first site through HQ, optional messages and restoration. Camera
 * action 40 resumes the sequence at the phase saved here. D_80214E84 stays set while a
 * site panel is active.
 */
void stage_map_update_site_overview(void)
{
    float position[3];
    void *args[3];
    s32 site;
    switch (D_80214F64) {
    case 0:
        if (stage_map_step_site_overview_delay() == 2) {
            ++D_80214F64;
            stage_map_get_site_overview_target(position);
            stage_map_begin_camera_action(position[0], position[1], position[2], D_8018F58C, 40);
        }
        break;
    case 1:
        stage_map_show_site_overview_message();
        /*
         * Stage 2 without bit 0 has a message only. Phase 102 inserts another delay
         * before phase 2 accepts input.
         */
        if (D_8018F481 == 2 && !func_0005c110(0)) {
            stage_map_reset_site_overview_delay();
            D_80214F64 += 101;
        } else ++D_80214F64;
        break;
    case 2:
        /*
         * Once the first message closes, wait for delay result 1 before moving to HQ.
         */
        if (D_8021AC2C) {
            if (stage_map_step_site_overview_delay() == 1) {
                func_0012EA80(-1, position);
                stage_map_begin_camera_action(position[0], position[1], position[2], D_8018F58C, 40);
                D_8021AC2C = 0;
                ++D_80214F64;
            }
        } else {
            /*
             * Wait for the site panel, or accept either action mask for message 0x2A.
             */
            if (!D_8021AFE9) {
                if (D_80214E84) break;
            } else if (!PRESSED()) break;
            func_00052284(D_801ED540.win);
            D_801ED540.id = -1;
            stage_map_reset_site_overview_delay();
            D_8021AC2C = 1;
        }
        break;
    case 3:
        /*
         * The first site with flag 0x10 supplies the HQ panel. A missing HQ would pass
         * the site count straight to the dispatcher.
         */
        for (site = 0; site < D_801F1070; ++site) {
            if (g_stage_site_records[site].flags & 16) break;
        }
        stage_site_dispatch_with_owner_faction((u16)site);
        SHOW(40, D_80193BF8, 2, 23);
        ++D_80214F64;
        break;
    case 4:
        if (!D_80214E84) {
            func_00052284(D_801ED540.win);
            D_801ED540.id = -1;
            stage_map_reset_site_overview_delay();
            ++D_80214F64;
        }
        break;
    case 5:
        if (stage_map_step_site_overview_delay() == 1) {
            /*
             * Stage setup converts a zero deadline hour to 0xFF. A deadline selects
             * 0x29 even on stage 4. Without one, only stage 4 shows 0x74.
             */
            if (D_801F0E0C != 255) {
                SHOW(41, D_8018F500, 2, 120);
                ++D_80214F64;
            } else if (D_8018F481 == 4) {
                SHOW(116, D_8018F500, 2, 120);
                ++D_80214F64;
            } else D_80214F64 += 2;
        }
        /* Fall through to process the dialog in the same update. */
    case 6:
        /* Require a live dialog with field26 clear and either action pressed. */
        if (D_801ED540.id != -1 && !D_801ED540.win->field26 && PRESSED()) {
            func_00052284(D_801ED540.win);
            D_801ED540.id = -1;
            if (D_8018F481 == 4) ++D_80214F64;
            else {
                /*
                 * Outside stage 4, dismissal schedules message 0x31 after 15 updates.
                 * The countdown shares its byte with the second image alpha.
                 */
                D_80214F64 = 20;
                D_8021AFE8 = 15;
            }
        }
        break;
    case 20:
        if (!--D_8021AFE8) {
            SHOW(49, D_8018F500, 1, 100);
            func_0015DF10(9);
            ++D_80214F64;
        }
        break;
    case 21:
        if (D_801ED540.id != -1 && !D_801ED540.win->field26 && PRESSED()) {
            func_00052284(D_801ED540.win);
            D_801ED540.id = -1;
            D_8021AFE8 = 0;
            D_80214F64 = 7;
        }
        break;
    case 7:
        /* Fade the scrolling rows first. Repeat entry goes straight to cleanup. */
        if (D_8021AFE7 >= 5) D_8021AFE7 -= 5;
        else {
            D_8021AFE7 = 0;
            D_8021AC18 = 0;
            ++D_80214F64;
            if (D_8021AFEA) D_80214F64 = 9;
        }
        break;
    case 8:
        /*
         * Recount on every call. All five fields must clamp in one update with the
         * second image at full opacity.
         */
        D_8021AC28 = 0;
        if (!D_8021AC18) {
            if (D_8021AFE8 < 251) D_8021AFE8 += 5;
            else D_8021AFE8 = 255;
            if (D_8021AFE8 == 255) D_8021AC18 = 1;
        }
        ADVANCE(D_8018F548, D_8021AFDC, D_8021AFD0);
        ADVANCE(D_8018F54C, D_8021AFE0, D_8021AFD4);
        ADVANCE(D_8018F550, D_8021AFE4, D_8021AFD8);
        ADVANCE(D_8018F551, D_8021AFE5, D_8021AFD9);
        ADVANCE(D_8018F552, D_8021AFE6, D_8021AFDA);
        if (D_8021AC28 >= 5 && D_8021AC18 == 1) ++D_80214F64;
        break;
    case 9:
        if (D_8021AFE8 >= 5) D_8021AFE8 -= 5;
        else D_8021AFE8 = 0;
        if (!D_8021AFE8) D_8021AC18 = 0;
        if (!D_8021AC18) {
            s32 *state = &D_801F0DE0;
            boot_command_stream_resource_node_dispatch(0x0218E9B4, 25, -20, 1);
            boot_command_stream_resource_node_dispatch(0x0218E9B4, 25, -20, 4);
            D_80214F64 = 0;
            *state = 0;
            D_801F0DE8 = 0;
            D_801F365D &= ~1;
            /*
             * Outside stages 0x3F through 0x42, open panel 0x100 if stage bit 0x22 is
             * clear. Set the bit to prevent a second opening. Map state 47 waits for
             * dismissal.
             */
            if (!func_0005c110(34) && !stage_is_id_3f_to_42()) {
                *state = 47;
                D_801F365D |= 1;
                D_8021AC20 = func_00054f10(D_8021AC24, 0x100, 152, 82, 168, 98, 39, 70, 281, 140);
                D_8021AC20->content->field5F4 = 4;
                D_8021AC20->content->key = 0x10000;
                func_0005c090(34, 1);
            }
            /*
             * This later write can override state 47. Any event flag from 5 through 10
             * adds one to the restored main menu position.
             */
            if (D_8021AFEA) {
                D_801F0DE0 = 3;
                D_801F3658 = -1;
                D_801F0DE8 = 0;
                D_801F0FE0 = 4;
                D_801F365D |= 1;
                if (func_00131660()) ++D_801F0FE0;
            }
            /*
             * The stage 2 move has final priority. Phase 10 returns to idle on
             * arrival.
             */
            if (D_8018F481 == 2 && func_0005c110(0) && !D_8021AFEB) {
                func_0012EA80(7, position);
                stage_map_begin_camera_action(position[0], position[1], position[2], D_8018F58C, 40);
                D_80214F64 = 10;
            }
        }
        break;
    case 10:
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        D_80214F64 = 0;
        D_801F365D &= ~1;
        break;
    case 102:
        /* From phase 102 the second delay result brings the sequence back to 2. */
        if (stage_map_step_site_overview_delay() == 2) D_80214F64 -= 100;
        break;
    }
}

#undef PRESSED
#undef SHOW
#undef ADVANCE

/* === Overview strips === */

/*
 * Advance the scroll by two pixels and pulse the first alpha below phase 7. D_8021AC18
 * switches direction at 120 and below 31, then serves as the full opacity latch in
 * phase 8.
 */
void stage_map_animate_site_overview_strips(void)
{
    D_8021AC1C += 2;
    /* Hold x at 96 in phases 8 through 19. Otherwise wrap at the 116 pixel pitch. */
    if ((u32)(D_80214F64 - 8) >= 12) {
        if (D_8021AC1C >= 0x74) {
            D_8021AC1C = 0;
        }
    } else {
        D_8021AC1C = 0x60;
    }
    if (D_80214F64 < 7) {
        if (D_8021AC18 == 0) {
            D_8021AFE7 += 5;
            if (D_8021AFE7 >= 0x78) {
                D_8021AC18 = 1;
            }
        } else {
            D_8021AFE7 -= 5;
            if (D_8021AFE7 < 0x1F) {
                D_8021AC18 = 0;
            }
        }
    }
}

#define QUARTER_PIXEL(x) ((s16)((u32)(x) << 2))
#define CLIPPED(x) (QUARTER_PIXEL(x) > 0 ? QUARTER_PIXEL(x) : 0)
#define RECT_COORD(x, y) (COMBAT_DRAW_FIELD(CLIPPED(x), 12, 12) | COMBAT_DRAW_FIELD(CLIPPED(y), 0, 12))
#define STEP(x) (QUARTER_PIXEL(x) * 8)
#define NEGATIVE_STEP(x) (STEP(x) < 0 ? STEP(x) : 0)

/* Clip negative screen coordinates and advance S and T past the clipped texels. */
void stage_map_draw_overview_texture_rect(s32 x0, s32 y0, s32 x1, s32 y1, s32 texture_s)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *rect = g_display_list_cursor++;
        rect->first = 0xE4000000 | COMBAT_DRAW_FIELD(CLIPPED(x1), 12, 12) |
                      COMBAT_DRAW_FIELD(CLIPPED(y1), 0, 12);
        rect->second = RECT_COORD(x0, y0);
        COMBAT_DRAW_PAIR(0xE1000000,
            COMBAT_DRAW_FIELD(((u32)texture_s << 5) - (QUARTER_PIXEL(x0) < 0 ? NEGATIVE_STEP(x0) : 0), 16, 16) |
            COMBAT_DRAW_FIELD(0 - ((s32)((u32)y0 << 2) < 0 ? NEGATIVE_STEP(y0) : 0), 0, 16));
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

#undef NEGATIVE_STEP
#undef STEP
#undef RECT_COORD
#undef CLIPPED
#undef QUARTER_PIXEL

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define PALETTE(resource) { \
    SYNC(); \
    EMIT(0xE3001001, 0x8000); \
    EMIT(0xFD100000, (u32)(resource)); \
    EMIT(0xE8000000, 0); \
    EMIT(0xF5000100, 0x07000000); \
    EMIT(0xE6000000, 0); \
    EMIT(0xF0000000, 0x073FC000); \
}
#define STRIP(resource, offset, load, tile, size) { \
    SYNC(); \
    EMIT(0xFD500000, (u32)(resource) + (offset)); \
    EMIT(0xF5500000, 0x07080200); \
    EMIT(0xE6000000, 0); \
    EMIT(0xF3000000, load); \
    SYNC(); \
    EMIT(tile, 0x80200); \
    EMIT(0xF2000000, size); \
}

/* The optional draw can update the scroll offset. Reload it before placing the next strip. */
#define DRAW_ROW(top, bottom) { \
    if (D_8021AC1C < 96) { \
        stage_map_draw_overview_texture_rect(0, top, 96 - D_8021AC1C, bottom, D_8021AC1C); \
        SYNC(); \
        x = 116 - D_8021AC1C; \
    } else { \
        x = 116 - D_8021AC1C; \
    } \
    stage_map_draw_overview_texture_rect(x, top, x + 96, bottom, 0); \
    SYNC(); \
    x += 116; \
    stage_map_draw_overview_texture_rect(x, top, x + 96, bottom, 0); \
    SYNC(); \
    x += 116; \
    stage_map_draw_overview_texture_rect(x, top, x + 96, bottom, 0); \
}

/* Draw two repeating rows at y = 190 and a separate 128 pixel image at y = 108. */
void stage_map_draw_site_overview_strips(void)
{
    s32 x, y;
    y = 190;
    EMIT(0xDE000000, (u32)D_80186BD0);
    EMIT(0xE200001C, 0x00504240);
    EMIT(0xFCFF9BFF, 0xFF34FE7F);
    EMIT(0xFB000000, 0xDFDFDF00 | D_8021AFE7);
    PALETTE(D_8021AFC8);
    STRIP(D_8021AFC8, 0x200, 0x071AF0AB, 0xF5481800, 0x17C020);
    DRAW_ROW(y, y + 9);
    STRIP(D_8021AFC8, 0x560, 0x071AF0AB, 0xF5481800, 0x17C020);
    y += 9;
    DRAW_ROW(y, y + 9);
    SYNC();
    EMIT(0xFCFF9BFF, 0xFF34FE7F);
    EMIT(0xFB000000, 0xDFDFDF00 | D_8021AFE8);
    PALETTE(D_8021AFCC);
    STRIP(D_8021AFCC, 0x200, 0x0727F080, 0xF5482000, 0x1FC024);
    stage_map_draw_overview_texture_rect(D_8021AC1C, 108, D_8021AC1C + 128, 118, 0);
    STRIP(D_8021AFCC, 0x700, 0x0723F080, 0xF5482000, 0x1FC020);
    stage_map_draw_overview_texture_rect(D_8021AC1C, 118, D_8021AC1C + 128, 128, 0);
    SYNC();
}

#undef EMIT
#undef SYNC
#undef PALETTE
#undef STRIP
#undef DRAW_ROW

/* === Delay and first site selection === */

/* Reset the result and elapsed call count together. */
void stage_map_reset_site_overview_delay(void)
{
    D_8021AFC0 = 0;
    D_8021AFC4 = 0;
}

/*
 * Return zero for the first 29 calls after reset. Call 30 returns 1 and call 31
 * returns 2 because the counter keeps advancing on every subsequent call.
 */
s32 stage_map_step_site_overview_delay(void)
{
    if (++D_8021AFC4 >= 30) {
        D_8021AFC0++;
    }
    return D_8021AFC0;
}

#define COPY_COORDINATE(index) do { position[index] = current[2 + (index)]; } while (0)

/*
 * Write the first camera target to the three floats at position. Stage 2 starts at HQ
 * unless stage bit 0 selects unit 30. Stages 0x2D and 0x2E use site 7.
 */
void stage_map_get_site_overview_target(float *position)
{
    const float *current;
    switch (D_8018F481) {
    case 2:
        func_0012EA80(-1, position);
        if (!func_0005c110(0)) break;
        /* Fall through to use the current position. */
    case 0x27:
    case 0x2f:
    case 0x30:
    case 0x33:
    case 0x3c:
    case 0x3d:
        /* Unit 30 supplies XYZ at offsets +8, +12 and +16, including its own Y. */
        current = D_801F0D28;
        COPY_COORDINATE(0);
        COPY_COORDINATE(1);
        COPY_COORDINATE(2);
        break;
    case 0x2d:
    case 0x2e:
        func_0012EA80(7, position);
        break;
    default:
        /*
         * A boss lookup of -1 selects HQ here. The panel path casts it to u16, so
         * check that the lookup succeeds when editing positions.
         */
        func_0012EA80(stage_site_find_boss_location(), position);
        break;
    }
}

#undef COPY_COORDINATE

/*
 * Choose the opening dialog and its first substitution for the current stage. Only the
 * stage 2 path with bit 0 clear sets D_8021AFE9 for direct input in phase 2. All other
 * branches dispatch a site panel.
 */
void stage_map_show_site_overview_message(void)
{
    void *args[3];
    switch (D_8018F481) {
    case 2:
        if (!func_0005c110(0)) {
            args[0] = D_8018F500;
            args[1] = D_8018F504;
            args[2] = D_8018F508;
            stage_map_update_message_dialog(0x2a, args[0], args[1], args[2], 2, 100);
            D_8021AFE9 = 1;
        } else {
            stage_site_dispatch_with_owner_faction((u16)stage_site_find_boss_location());
            args[0] = D_8018F500;
            args[1] = D_8018F504;
            args[2] = D_8018F508;
            stage_map_update_message_dialog(0x27, args[0], args[1], args[2], 2, 37);
        }
        break;
    case 0x27:
    case 0x2f:
    case 0x30:
    case 0x33:
    case 0x3c:
    case 0x3d:
        stage_site_dispatch_with_owner_faction((u16)stage_site_find_boss_location());
        /*
         * For 0x2B use squad 31 member zero only on 0x2F or 0x3C with bit 0 clear. The
         * two member bytes are one 0x19 byte squad record apart.
         */
        if (((D_8018F481 == 0x27) | (D_8018F481 == 0x30)) ||
            ((D_8018F481 == 0x3D) | (D_8018F481 == 0x33)) || func_0005c110(0))
            goto primary;
        args[0] = g_scenario_character_records[D_801974F9].name;
        goto selected;
    primary:
        args[0] = g_scenario_character_records[D_801974E0].name;
    selected:
        args[1] = D_8018F504;
        args[2] = D_8018F508;
        stage_map_update_message_dialog(0x2b, args[0], args[1], args[2], 2, 37);
        break;
    case 0x2d:
    case 0x2e:
        stage_site_dispatch_with_owner_faction(7);
        args[0] = D_8018F500;
        args[1] = D_8018F504;
        args[2] = D_8018F508;
        stage_map_update_message_dialog(0x2e, args[0], args[1], args[2], 2, 37);
        break;
    default:
        stage_site_dispatch_with_owner_faction((u16)stage_site_find_boss_location());
        args[0] = D_8018F500;
        args[1] = D_8018F504;
        args[2] = D_8018F508;
        /* These three stages keep the boss panel but substitute dialog 0x7E. */
        stage_map_update_message_dialog(D_8018F481 == 0x25 || D_8018F481 == 0x26 || D_8018F481 == 0x32 ? 0x7e : 0x27,
                       args[0], args[1], args[2], 2, 37);
        break;
    }
}

/* Return state 47 to idle and unlock the cursor once panel 0x100 is absent. */
void stage_map_wait_for_overview_panel_close(void)
{
    if (func_0005526c(0x100) == 0) {
        D_801F0DE0 = 0;
        D_801F365D &= 0xFE;
    }
}
