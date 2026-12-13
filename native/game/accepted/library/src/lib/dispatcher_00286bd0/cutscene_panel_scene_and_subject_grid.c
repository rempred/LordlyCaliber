/*
 * Cutscene panel scene, dated event list and subject grid.
 * Story commands select visible text lines, subject paragraphs and a grid layout.
 * PanelParameters holds shared images and menu state. The dated list combines
 * D_80197810 with one optional TimeStamp at D_8023DF10 without moving base rows.
 *
 * For grid edits, choose the layout with story command 0x1F and set paragraph
 * variants with 0x1E before cutscene command 0x82 builds the grid. The loader
 * drops subjects and paths during setup, leaving their slot numbers intact.
 * The links control drawing and focus within this panel.
 *
 * g_cutscene_panel_position_state spans 0x248 bytes. Its subjects array covers
 * several kinds of storage. Slots 0 to 49 hold subjects, 50 to 89 paths,
 * 90 to 99 areas, 100 to 109 marker groups and 130 to 139 images. The cursor
 * also uses part of this allocation for coordinates, history and control bytes.
 */

#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/boot_display_frame_buffers.h"
#include "game/boot_memory_copy.h"
#include "game/chapter_card.h"
#include "game/character_record.h"
#include "game/class_sprite.h"
#include "game/combat_draw.h"
#include "game/cutscene_panel_resource.h"
#include "game/cutscene_panel_timestamp.h"
#include "game/cutscene_panels.h"
#include "game/cutscene_path_points.h"
#include "game/cutscene_sprite_rect.h"
#include "game/cutscene_sprite_subject.h"
#include "game/framebuffer_list.h"
#include "game/sound_channel_table.h"
#include "game/story_event_entry.h"
#include "game/title_image_header.h"

typedef struct {
    u16 year;
    u8 month;
    u8 day;
} Date28;

typedef struct CardMatrix {
    u32 words[16];
} CardMatrix;

typedef float f32;

/* Box paths reuse the first two point pairs and the first column and row of a path. */
typedef struct {
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
    u8 unk08[0x58];
    u8 col;
    u8 unk61[0xF];
    u8 row;
} Box28;

/* The loader in func_0028CA1C allocates two extra bytes after the path. */
typedef struct {
    union {
        CutscenePathPoints data;
        /* The final lookahead can reach the first direction bytes. */
        CutscenePathPoint points[17];
    } view;
    u8 alpha;
    u8 style;
} PathRecord;

/* Endpoint and turn codes index the same three offsets within a grid cell. */
static struct {
    CutscenePointOffsets values;
    u8 pad[5];
} point_offsets = { {{ 0x16, 0x1C, 0x22 }}, { 0 } };

/* Use the same private table in the shared inline turn helper. */
#define D_8023E178 (point_offsets.values)
#include "game/cutscene_path_turn.h"
#undef D_8023E178

/* D_8023DF18 lists IDs. The same index selects a story variant and a paragraph base. */
extern u8 D_8023E5FF[];
extern u8 D_8023DF18[];

u8 D_8023E5D0[47];

extern u8 D_80196A32;
extern u8 D_80196A33;
extern Date28 D_80196A72;
extern Date28 D_8023DC9C[];
extern Date28 D_8023DCF8[];
extern Date28 D_8023DE84;
extern Date28 D_8023DEAC;
extern Date28 D_8023DEF4;
extern Date28 D_8023DF00;
extern Date28 D_8023DF08;
extern u16 g_calendar_date;
extern TimeStamp D_8023DF10;
extern TimeStamp D_80197810[];
extern u8 D_80193678[];
extern s16 D_8023DF16;

/* Paragraph bases come from entry 0 of the grid archive. */
static u8 D_8023E5A0[47];

extern SoundChannel g_bgm_sound_channel;
extern struct {
    u8 field00;
    u8 pad01[5];
    s16 field06;
} data_00299e50;
extern void *D_8023DE38;
extern void *D_8018F1A4;
extern s16 D_8022A994;
extern s32 D_8022A990;
extern volatile u8 D_800A81F0;
extern volatile u16 D_800C4BE4;
extern u16 D_800E79E0;
extern u8 D_8022A996;
extern CardMatrix *D_801969B0;
extern CombatDrawVertex *D_80197178;
extern void *D_800A8204[3];
extern void *D_800C4BB8;
extern u8 D_800E7A0C;
extern void *D_8018FC08;
extern void *D_8018FC0C;
extern u8 D_8023DE3C;
extern void *D_8018FC00[2];
extern u8 D_8023DF0C;
extern s32 D_8023DE40;
extern s32 D_8023DE44;
extern void *g_resource_state_word;
extern void *D_800E8210;
extern u8 D_80186380[];
extern CombatDrawCommand D_8023DF48[];

void *func_00001330(u32 size);
void *func_000016C4(void *p);
void bzero(void *p, s32 n);
void *D_8009DBB8(void *dst, u32 handle);
void *D_8009DD38(u32 handle);
void *func_00070F30(u32 size);
void *resource_dma_read(void *buffer, u32 key);
void *resource_load_decompressed(u32 key);
void *resource_free(void *buffer);
void cutscene_script_load(s32 scenario, s32 mode);
void cutscene_script_restore_panel_context(void);
s32 func_00284288(void);
u8 func_00042c30(void);
void cutscene_draw_background_image(TitleImageHeader *image);
void cutscene_panel_draw_active(void);
void func_00019e10(void);
void D_8016CD5C(s32 a);
void cutscene_script_free_all(void);
void func_0004ef58(void);
void func_0004ef18(void);
void cutscene_panel_bounds_free(void);
void func_0028364C(void);
void cutscene_panel_clip_grid_areas(signed short, signed short);
void func_0001a050(void);
u32 osVirtualToPhysical(void *p);
void cutscene_panel_update_grid_cursor(void);
void guTranslate(CardMatrix *m, f32 x, f32 y, f32 z);
void func_000225d0(void *, float, float, float, float, float, float, float);
void cutscene_panel_draw_grid_areas(void);
void cutscene_panel_draw_grid_subjects(void);
void cutscene_panel_draw_grid_cursor(void);
void *func_0002CD70(void *dst, int value, unsigned int size);
u32 func_8007A7E0(const u8 *source);
u32 boot_lzss_decompress(u8 *dst, const u8 *source);
void *resource_alloc(u32 bytes);
s32 event_flag_test(s16 flag);

static void func_0028B504(void);
static void func_0028B7A4(void);
static void func_0028BCB8(u8 first, u8 second);
void cutscene_panel_draw_grid_paths(u8 mode);
static void func_0028CA1C(s16 scene_id);
static void func_0028CFD8(u8 first, u8 second);

/* === Story controls for panel content === */

/*
 * Story commands 0x1C and 0x1D set and clear one visibility bit. The first
 * argument is unused. Only set == 1 sets the bit. Preset 11 enables the
 * first 64 bits before running story row 0x43 entry 4 or 5 to filter them.
 */
void cutscene_panel_set_line_visibility(s32 unused, s32 n, u8 set) {
    u8 i;
    /* Subtract one and keep the low byte. Line 9 uses byte 1 bit 0. Zero wraps to 255. */
    i = n - 1;
    if (set == 1) {
        D_8023E5FF[i / 8] |= 1 << (i % 8);
    } else {
        D_8023E5FF[i / 8] &= ~(1 << (i % 8));
    }
}

/*
 * Return bit n, counting from zero. The title loader tests the bit for
 * the row following a line break. Entry 1 keeps rows even if the bit is clear.
 */
s32 cutscene_panel_test_line_visibility(s16 n) {
    return (D_8023E5FF[n / 8] >> (n % 8)) & 1;
}

/*
 * Story command 0x1E stores val for the first matching ID. Zero disables
 * the paragraph. An ID absent before the 0xFF terminator changes nothing.
 */
void cutscene_panel_set_subject_text_variant(u8 id, u8 val) {
    s16 i;
    for (i = 0; D_8023DF18[i] != 0xFF; i++) {
        if (D_8023DF18[i] == id) {
            D_8023E5D0[i] = val;
            return;
        }
    }
}

/* Story command 0x1F writes D_8023DF0C for the next grid load. */
void cutscene_panel_set_grid_scene_id(unsigned char value)
{
    *(unsigned char *)0x8023DF0C = value;
}

/* === Subject age and dated events === */

/*
 * Choose the reference date for this signed subject ID and return the year
 * difference plus one on or after its month and day. The text handler for
 * 0x81E3 caps the displayed value at 99 after this calculation.
 */
s16 cutscene_panel_calculate_subject_age(s16 id) {
    Date28 *d;
    s16 age;
    if (id == 0xDC) {
        d = &D_8023DEAC;
    } else if (id == 0xDD) {
        d = &D_8023DE84;
    } else if (id < 0x54) {
        /* The name menu sets year 234 before month 4 day 2, otherwise 233. */
        d = &D_80196A72;
    } else if (id == 0xB7) {
        d = &D_8023DEF4;
    } else if ((u16)(id - 0x99) < 3) {
        /* IDs 0x99 through 0x9B index this table by the full ID. */
        d = &D_8023DC9C[id];
    } else if (id == 0x96) {
        d = &D_8023DF08;
    } else if (id < 0xC8) {
        d = &D_8023DCF8[id];
    } else {
        d = &D_8023DF00;
    }
    age = g_calendar_date - d->year;
    /* The inclusive comparison uses a weight of 30 per month, independent of month lengths. */
    if (d->month * 30 + d->day <= D_80196A32 * 30 + D_80196A33) {
        age++;
    }
    return age;
}

/*
 * Return 1 if a sorts strictly after b, otherwise 0. The panel weights
 * year, month and day by 600, 30 and 1. Story command 0x15 uses 40 for
 * the month when inserting a stored event. The scan below has its own copy.
 */
s32 cutscene_panel_timestamp_is_after(TimeStamp *a, TimeStamp *b) {
    s32 va = a->lo + a->mid * 30 + a->hi * 600;
    s32 vb = b->lo + b->mid * 30 + b->hi * 600;
    return vb < va;
}

/* This local short result preserves KMC's branch form when inlined.
 * The public cutscene_panel_timestamp_is_after returns an int. */
static inline s16 timestamp_precedes_short(TimeStamp *a, TimeStamp *b) {
    /* Return 1 when the first argument has the larger date key. */
    s32 va = a->lo + a->mid * 30 + a->hi * 600;
    s32 vb = b->lo + b->mid * 30 + b->hi * 600;
    if (vb >= va) {
        return 0;
    }
    return 1;
}

/*
 * Find the display position for the extra event. Story selector 0xEB
 * supplies its ID and 0xEE through 0xF0 supply year, month and day.
 * A zero ID, zero year or no larger key leaves the insertion index alone.
 */
static void func_0028aa4c(void) {
    s16 i;
    /* Copy just the date into bytes 2 to 5, preserving the ID and byte 1. */
    memcpy_aligned((u8 *)&D_8023DF10 + 2, D_80193678, 4);
    if (*(u8 *)&D_8023DF10 != 0 && D_8023DF10.hi != 0) {
        /* Scan up to 121 dates, including unused rows. Equal keys stay ahead. */
        for (i = 0; i < 0x79; i++) {
            if (timestamp_precedes_short(&D_80197810[i], &D_8023DF10) == 1) {
                D_8023DF16 = i;
                return;
            }
        }
    }
}

/*
 * Return a pointer for a zero based event index in the merged list.
 * The list formatter adds year and month headings separately. Preset 18
 * uses the returned ID byte to select the detail paragraph in entry 5.
 * An unused base row with ID 0xFF returns null. No index check occurs here.
 */
TimeStamp *cutscene_panel_get_event_timestamp(u8 index) {
    /* A missing year cancels insertion. This lookup does not retest the extra ID. */
    if (D_8023DF10.hi == 0) {
        D_8023DF16 = -1;
    }
    if (D_8023DF16 == index) {
        return &D_8023DF10;
    }
    /* After the inserted row, display index i refers to base row i - 1. */
    if (D_8023DF16 != -1 && D_8023DF16 < index) {
        index--;
    }
    if (D_80197810[index].unk00[0] != 0xFF) {
        return &D_80197810[index];
    }
    return 0;
}

/*
 * Return the paragraph number for the low ID byte in text archive
 * 0x018855FE entry 2. Unknown IDs and zero variants return zero. The sum
 * base + variant - 1 wraps to a byte. For example, 256 disables the entry
 * and 257 selects paragraph 1. Lookup28 repeats this rule during filtering.
 */
s32 cutscene_panel_get_subject_paragraph(s32 id) {
    s16 slot;
    u8 start;

    for (slot = 0; D_8023DF18[slot] != 0xFF; slot++) {
        if (D_8023DF18[slot] == (u8)id) {
            u8 count = D_8023E5D0[slot];
            if (count == 0) {
                return 0;
            }
            /* Variant 1 selects the base itself. */
            count += (u8)-1;
            start = D_8023E5A0[slot];
            count += start;
            return count;
        }
    }
    return 0;
}

/* === Image layout and panel resources === */

/* Return padded row bytes. Four texels take 16 bytes in format 3 or 8 bytes in format 2. */
s32 cutscene_image_row_bytes(s32 format, u32 width)
{
    u32 rowBytes;

    if (format == 3) {
        rowBytes = ((width + 3) >> 2) << 4;
    } else if (format == 2) {
        rowBytes = ((width + 3) >> 2) << 3;
    /* The other groups pack 16 texels per eight bytes, or eight for format 1. */
    } else if (format != 1) {
        rowBytes = ((width + 15) >> 4) << 3;
    } else {
        rowBytes = ((width + 7) >> 3) << 3;
    }
    return rowBytes;
}

/* Round the width in texels to groups of 4 for formats 2 and 3, 8 for 1, or 16 otherwise. */
u32 cutscene_image_tile_width(s32 format, u32 width)
{
    u32 tileWidth;

    /* Keep the format 3 and 2 tests separate to preserve the shared tail. */
    if (format == 3) {
        tileWidth = ((width + 3) >> 2) << 2;
    } else if (format == 2) {
        tileWidth = ((width + 3) >> 2) << 2;
    } else if (format != 1) {
        tileWidth = ((width + 15) >> 4) << 4;
    } else {
        tileWidth = ((width + 7) >> 3) << 3;
    }
    return tileWidth;
}

/* Allocate fresh PanelParameters and load the background, class sprite and header images. */
void cutscene_panel_init_resources(void) {
    u8 *raw;
    g_cutscene_panel_params = func_00001330(sizeof(PanelParameters));
    bzero(g_cutscene_panel_params, sizeof(PanelParameters));
    raw = D_8009DBB8(0, 0x1890C90);
    /* Offset 0x4C selects the same directory word as keys[19] in scene initialization. */
    g_cutscene_panel_params->field14 = D_8009DD38(*(u32 *)(raw + 0x4C));
    func_000016C4(raw);
    g_cutscene_panel_params->field10 = D_8016FBE0(0x7D, 0, &g_cutscene_panel_params->field00);
    g_cutscene_panel_params->field08 = cutscene_panel_load_resource(&g_cutscene_panel_params->field04);
    g_cutscene_panel_params->field0C = D_8009DD38(0x1885534);
    D_800EA6B0(&g_bgm_sound_channel, 7, 5);
}

/* === Panel scene lifetime === */

/*
 * Reset the 47 subject variants and run story row 0x43 entries 0, 1 and 2
 * in order before placing the extra event. Initialize the panel resources
 * and script, then restore any saved panel context before the first pass.
 */
void cutscene_panel_scene_init(void)
{
    u32 *keys;

    bzero(D_8023E5D0, 0x2F);
    data_00299e50.field06 = -1;
    data_00299e50.field00 = 0;
    story_event_run_entry_with_saved_context(0x43, 0);
    story_event_run_entry_with_saved_context(0x43, 1);
    story_event_run_entry_with_saved_context(0x43, 2);
    func_0028aa4c();

    g_cutscene_panel_params = func_00070F30(sizeof(PanelParameters));
    bzero(g_cutscene_panel_params, sizeof(PanelParameters));
    keys = resource_dma_read(0, 0x01890C90);
    g_cutscene_panel_params->field14 = resource_load_decompressed(keys[19]);
    resource_free((u8 *)keys);

    /*
     * field10 owns the class 0x7D sprite and field00 points to its palette.
     * field08 holds the first header image and field04 its trailing palette.
     */
    g_cutscene_panel_params->field10 = func_8016FBE0(0x7D, 0, &g_cutscene_panel_params->field00);
    g_cutscene_panel_params->field08 = cutscene_panel_load_resource(&g_cutscene_panel_params->field04);
    g_cutscene_panel_params->field0C = resource_load_decompressed(0x01885534);
    func_800EA6B0(&g_bgm_sound_channel, 7, 5);
    D_8023DE38 = 0;

    g_cutscene_scene_manager = func_00070F30(0x1CB8);
    bzero(g_cutscene_scene_manager, 0x1CB8);
    cutscene_script_load(D_8022A994, 0);
    /* D_8018F1A4 identifies the saved script position, text and list selections. */
    if (D_8018F1A4 != 0) {
        cutscene_script_restore_panel_context();
    }
    D_8022A990 = 0;
    func_00284288();
}

/* Prepare the grid or the optional background, then draw active panels over that layer. */
void cutscene_panel_scene_draw(void)
{
    {
        /* The indexed pool expressions preserve the folded load registers. */
        volatile BootFrameBuffers *graphics = g_active_frame_buffers;

        D_8022A996 = D_800A81F0;
        D_801969B0 = &((CardMatrix *)graphics->matrix_slots)[D_800C4BE4];
        D_80197178 = &((CombatDrawVertex *)graphics->slot4)[D_800E79E0];
    }

    if (func_00042c30() != 0) {
        func_0028B504();
        func_0028B7A4();
    } else {
        PanelParameters *parameters = g_cutscene_panel_params;

        /* In this branch field66 value 2 suppresses the background even when loaded. */
        if (parameters->field66 != 2 && parameters->field14 != 0) {
            cutscene_draw_background_image(parameters->field14);
        }
    }
    cutscene_panel_draw_active();

    {
        BootFrameBuffers *graphics = g_active_frame_buffers;
        u16 matrixCount = D_800C4BE4;
        u16 vertexCount;

        D_800C4BE4 = matrixCount + (D_801969B0 - (((CardMatrix *)graphics->matrix_slots) + matrixCount));
        vertexCount = D_800E79E0;
        D_800E79E0 = vertexCount + (D_80197178 - (((CombatDrawVertex *)graphics->slot4) + vertexCount));
    }
}

/* Select the three buffers at D_800A8204 and publish the first as D_800C4BB8. */
inline void cutscene_panel_select_three_framebuffers(void) {
    func_00019e10();
    func_00019eb0(D_800A8204, 3);
    D_800C4BB8 = D_800A8204[0];
    func_00019e10();
    D_8016CD5C(0);
    D_800E7A0C = 1;
}

/*
 * Free all panel slots, scripts, shared resources, bounds and buffer allocations.
 * The grid has a separate release path in cutscene_panel_free_subject_grid.
 */
void cutscene_panel_scene_cleanup(void)
{
    cutscene_panel_free_slot(-1);
    cutscene_script_free_all();
    func_0004ef58();
    func_0004ef18();

    resource_free((u8 *)g_cutscene_scene_manager);
    g_cutscene_scene_manager = 0;

    resource_free(g_cutscene_panel_params->field14);
    resource_free(g_cutscene_panel_params->field10);
    resource_free(g_cutscene_panel_params->field08);
    resource_free(g_cutscene_panel_params->field0C);
    resource_free((u8 *)g_cutscene_panel_params);

    func_80079618(-0x11);
    cutscene_panel_bounds_free();
    func_0028364C();
    resource_free(D_8018FC08);
    resource_free(D_8018FC0C);
}

/* Follow link04, freeing each panel and its content. Retain the empty list head. */
void panel_list_clear(void) {
    Panel *n;
    Panel *cur;
    if (g_panel_list != 0) {
        n = g_panel_list->link04;
        while (n != 0) {
            cur = n;
            if (cur->content != 0) {
                func_000016C4(cur->content);
            }
            n = cur->link04;
            func_000016C4(cur);
        }
        g_panel_list->count = 0;
        g_panel_list->link04 = 0;
    }
}

/* Select the two buffers at D_8018FC00 and reset the initial fill counter. */
void cutscene_panel_select_two_framebuffers(void) {
    func_00019e10();
    func_00019eb0(D_8018FC00, 2);
    func_00019e10();
    D_8016CD5C(1);
    D_800E7A0C = 0;
    D_8023DE3C = 0;
}

/* === Grid lifetime and draw order === */

/*
 * Cutscene command 0x82 replaces the background with a grid. Load and
 * filter the selected layout before building path points, choosing sprites
 * and clipping areas to the starting view.
 */
void cutscene_panel_init_subject_grid(void) {
    func_00019e10();
    func_00019eb0(D_8018FC00, 2);
    func_00019e10();
    D_8016CD5C(1);
    D_800E7A0C = 0;
    D_8023DE3C = 0;
    func_000016C4(g_cutscene_panel_params->field14);
    g_cutscene_panel_params->field14 = 0;
    g_cutscene_panel_position_state = func_00001330(0x248);
    bzero(g_cutscene_panel_position_state, 0x248);
    /* Initial screen offsets (52, 54) also anchor the cursor hit test. */
    D_8023DE40 = 0x34;
    D_8023DE44 = 0x36;
    func_0028CA1C(D_8023DF0C);
    /* Bytes 0x244 and 0x245 are the origin column and row used for clipping. */
    func_0028BCB8(((u8 *)g_cutscene_panel_position_state)[0x244], ((u8 *)g_cutscene_panel_position_state)[0x245]);
    func_0028CFD8(((u8 *)g_cutscene_panel_position_state)[0x244], ((u8 *)g_cutscene_panel_position_state)[0x245]);
    cutscene_panel_clip_grid_areas(((u8 *)g_cutscene_panel_position_state)[0x244], ((u8 *)g_cutscene_panel_position_state)[0x245]);
}

/*
 * Cutscene command 0x86 returns to three buffers, releases the grid and
 * reloads background key 19. Each subject palette lies inside its sprite.
 */
void cutscene_panel_free_subject_grid(void) {
    s32 i;
    u8 *raw;
    cutscene_panel_select_three_framebuffers();
    func_0001a050();
    for (i = 0; i < 50; i++) {
        if (g_cutscene_panel_position_state->subjects[i] != 0) {
            func_000016C4(((PanelSpriteSubject *)g_cutscene_panel_position_state->subjects[i])->sprite);
            func_000016C4(g_cutscene_panel_position_state->subjects[i]);
        }
    }
    /* Release the ten images separately from the areas, paths and marker groups. */
    for (i = 0; i < 10; i++) {
        func_000016C4(g_cutscene_panel_position_state->subjects[130 + i]);
    }
    for (i = 0; i < 10; i++) {
        if (g_cutscene_panel_position_state->subjects[90 + i] != 0) {
            func_000016C4(g_cutscene_panel_position_state->subjects[90 + i]);
        }
    }
    for (i = 0; i < 40; i++) {
        if (g_cutscene_panel_position_state->subjects[50 + i] != 0) {
            func_000016C4(g_cutscene_panel_position_state->subjects[50 + i]);
        }
    }
    for (i = 0; i < 10; i++) {
        if (g_cutscene_panel_position_state->subjects[100 + i] != 0) {
            func_000016C4(g_cutscene_panel_position_state->subjects[100 + i]);
        }
    }
    func_000016C4(g_cutscene_panel_position_state);
    g_cutscene_panel_position_state = 0;
    raw = D_8009DBB8(0, 0x1890C90);
    g_cutscene_panel_params->field14 = D_8009DD38(*(u32 *)(raw + 0x4C));
    func_000016C4(raw);
}

/* Fill the optional resource target and fill the current target while D_8023DE3C is below 2. */
static void func_0028B504(void) {
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (u32)(0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (u32)(0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3000A01); _g->second = (u32)(0x300000); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (u32)(0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE200001C); _g->second = (u32)(0); };
    if (g_resource_state_word != 0) {
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFE000000); _g->second = (u32)((u32)g_resource_state_word - 0x80000000); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFF10027F); _g->second = (u32)((u32)g_resource_state_word - 0x80000000); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF7000000); _g->second = (u32)(0xFFFCFFFC); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (u32)(0); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xDE000000); _g->second = (u32)(D_80186380); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (u32)(0); };
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFF10027F); _g->second = (u32)(osVirtualToPhysical(D_800E8210)); };
    if (D_8023DE3C < 2) {
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF7000000); _g->second = (u32)(0x10001); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (u32)(0); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xDE000000); _g->second = (u32)(D_80186380); };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (u32)(0); };
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (u32)(0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (u32)(0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3000A01); _g->second = (u32)(0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (u32)(0); };
    if (D_8023DE3C < 5) {
        D_8023DE3C++;
    }
}

/* Forward the scene tick to the cursor update, which skips an absent grid. */
void cutscene_panel_scene_update_cursor(void) {
    cutscene_panel_update_grid_cursor();
}

/* Set up matrices and draw areas, ordinary paths, subjects and cursor when byte 0x238 is clear. */
static void func_0028B7A4(void) {
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, -1000.0f, 2000.0f, 1.0f);
    {
        CombatDrawCommand *_g = g_display_list_cursor++;
        _g->first = 0xDA380007;
        _g->second = (u32)D_801969B0++;
    }
    guTranslate(D_801969B0, 0.0f, 0.0f, 0.0f);
    {
        CombatDrawCommand *_g = g_display_list_cursor++;
        _g->first = 0xDA380003;
        _g->second = (u32)D_801969B0++;
    }
    if (((u8 *)g_cutscene_panel_position_state)[0x238] == 0) {
        cutscene_panel_draw_grid_areas();
        cutscene_panel_draw_grid_paths(0);
        cutscene_panel_draw_grid_subjects();
        cutscene_panel_draw_grid_cursor();
    }
}

/* === Path geometry in grid pixels === */

/*
 * Write an endpoint at index point for the given cell. Directions 0xA0,
 * 0xB0, 0xC0 and 0xD0 select top, left, right and bottom respectively.
 * The low three flag bits index offsets 22, 28 and 34. Only indices 0 to 2 exist.
 */
void cutscene_panel_set_path_endpoint(u8 direction, u8 flags, u8 point, u8 cell, CutscenePathPoints *path) {
    CutscenePointOffsets offsets = point_offsets.values;
    s32 index = flags & 7;

    path->points[point].x = path->columns[cell] * 60;
    path->points[point].y = path->rows[cell] * 72;
    /* Bit 3 moves the endpoint 18 pixels inward from its edge. */
    if (flags & 8) {
        switch (direction) {
        case 0xA0: path->points[point].y += 18; break;
        case 0xB0: path->points[point].x += 18; break;
        case 0xC0: path->points[point].x -= 18; break;
        case 0xD0: path->points[point].y -= 18; break;
        }
    }
    switch (direction) {
    case 0xA0:
        path->points[point].x += *(u8 *)((u32)index + (u32)offsets.offsets);
        break;
    case 0xB0:
        /* Horizontal exits add eight to the offset along the 72 pixel side. */
        path->points[point].y += 8 + *(u8 *)((u32)index + (u32)offsets.offsets);
        break;
    case 0xC0:
        path->points[point].x += 60;
        path->points[point].y += 8 + *(u8 *)((u32)index + (u32)offsets.offsets);
        break;
    case 0xD0:
        path->points[point].x += *(u8 *)((u32)index + (u32)offsets.offsets);
        path->points[point].y += 72;
        break;
    }
}

/* Write the intersection of the two direction offsets in cell to the requested point. */
void cutscene_panel_set_path_turn_point(u8 first, u8 second, u8 point, u8 cell, CutscenePathPoints *path) {
    add_turn_point(first, second, point, cell, path);
}

/* Return zero for opposite edges A and D or B and C in either order, and one otherwise. */
s32 cutscene_panel_path_is_turn(s32 a, s32 b) {
    switch (b & 0xF0) {
        case 0xA0:
            return (a & 0xF0) != 0xD0;
        case 0xB0:
            return (a & 0xF0) != 0xC0;
        case 0xC0:
            return (a & 0xF0) != 0xB0;
        case 0xD0:
            return (a & 0xF0) != 0xA0;
    }
    return 1;
}

/* Set the box corners within the cell. Kind 0xA0 ends at (48, 58), all others at (44, 62). */
void cutscene_panel_set_path_box(u8 kind, Box28 *p) {
    p->x0 = p->col * 60 + 12;
    p->y0 = p->row * 72 + 10;
    if (kind == 0xA0) {
        p->x1 = p->col * 60 + 0x30;
        p->y1 = p->row * 72 + 0x3A;
    } else {
        p->x1 = p->col * 60 + 0x2C;
        p->y1 = p->row * 72 + 0x3E;
    }
}

/* Apply the same opposing edge test to the packed direction bytes during path construction. */
static inline u8 is_turn(u8 first, u8 second) {
    switch (second & 0xF0) {
    case 0xA0:
        if ((first & 0xF0) == 0xD0) {
            return 0;
        }
        return 1;
    case 0xB0:
        if ((first & 0xF0) == 0xC0) {
            return 0;
        }
        return 1;
    case 0xC0:
        if ((first & 0xF0) == 0xB0) {
            return 0;
        }
        return 1;
    case 0xD0:
        if ((first & 0xF0) == 0xA0) {
            return 0;
        }
        return 1;
    default:
        return 1;
    }
}

/*
 * Build grid coordinates for each surviving path. The origin arguments
 * are unused here. Scrolling is applied when drawing. Reserve room in the
 * 16 point array for both endpoints, each turn and a final unused pair.
 */
static void func_0028BCB8(u8 first, u8 second) {
    u16 slot;

    for (slot = 0; slot < 40; slot++) {
        CutscenePathPoints *path = (CutscenePathPoints *)g_cutscene_panel_position_state->subjects[slot + 50];
        u16 cell;
        u8 point;
        u8 from, to;

        if (!path) {
            continue;
        }
        /* The renderer stops at a point whose X is still 0xFFFF. */
        func_0002CD70(path, 0xFF, 0x40);
        from = path->first_directions[0];
        /* A low nibble of 0xF encodes a box directly in the first cell. */
        if ((from & 0xF) == 0xF) {
            path->points[0].x = path->columns[0] * 60 + 12;
            path->points[0].y = path->rows[0] * 72 + 10;
            if ((from & 0xF0) == 0xA0) {
                path->points[1].x = path->columns[0] * 60 + 48;
                path->points[1].y = path->rows[0] * 72 + 58;
            } else {
                path->points[1].x = path->columns[0] * 60 + 44;
                path->points[1].y = path->rows[0] * 72 + 62;
            }
            continue;
        }
        cutscene_panel_set_path_endpoint(from & 0xF0, from & 0xF, 0, 0, path);
        point = 1;
        for (cell = 0; cell < 16; cell++) {
            from = path->first_directions[cell];
            to = path->second_directions[cell];
            if (is_turn(from, to) == 1) {
                add_turn_point(from, to, point, cell, path);
                point++;
            }
            /*
             * Offset 0x41 + cell reads the next first direction. Leave a zero
             * before this lookahead reaches the second directions at 0x50.
             */
            if (*(u8 *)((u32)path + (u32)cell + 0x41) == 0) {
                break;
            }
        }
        cutscene_panel_set_path_endpoint(to & 0xF0, to & 0xF, point, cell, path);
    }
}

/* Append the shared panel setup display list and advance the command cursor. */
void cutscene_panel_emit_setup_list(void) {
    CombatDrawCommand *g = g_display_list_cursor++;
    g->first = 0xDE000000;
    g->second = (u32)D_8023DF48;
}

/* Return the byte paragraph used for filtering, with zero for missing or disabled entries. */
static inline u8 Lookup28(u8 id) {
    s16 i;
    u8 v;
    for (i = 0; D_8023DF18[i] != 0xFF; i++) {
        if (D_8023DF18[i] == id) {
            v = D_8023E5D0[i];
            if (v == 0) {
                return 0;
            }
            return D_8023E5A0[i] + (u8)(v - 1);
        }
    }
    return 0;
}

/* === Subject and path visibility === */

/*
 * Mark unavailable subjects before examining their links so a reference
 * can point to a later slot. Remove every path owned by a marked subject
 * or referencing a marked ID, then free that subject without renumbering.
 */
static void func_0028C014(void) {
    u8 removed_ids[50];
    PanelSubject *subject;
    s32 i;
    s32 j;
    s32 k;
    u16 reference;
    bzero(removed_ids, 50);
    for (i = 0; i < 50; i++) {
        subject = g_cutscene_panel_position_state->subjects[i];
        if (subject != 0 && Lookup28((u8)subject->field2C) == 0) {
            /* Zero means unmarked, so an ID with low byte zero cannot mark its slot. */
            removed_ids[i] = subject->field2C;
        }
    }
    for (i = 0; i < 50; i++) {
        subject = g_cutscene_panel_position_state->subjects[i];
        if (subject == 0) {
            continue;
        }
        /* Byte 7 counts links. Bytes starting at 8 index the path slots relative to 50. */
        for (j = 0; j < subject->pad00[7]; j++) {
            if (removed_ids[i]) {
                func_000016C4(g_cutscene_panel_position_state->subjects[50 + subject->pad00[8 + j]]);
                g_cutscene_panel_position_state->subjects[50 + subject->pad00[8 + j]] = 0;
            }
            /* Filtering uses only the nonzero low byte of each key. Focus also examines group bits. */
            reference = ((u16 *)(subject->pad00 + 0x14))[j];
            if (reference & 0xFF) {
                u8 reference_id = reference;
                for (k = 0; k < 50; k++) {
                    if (removed_ids[k] == reference_id) {
                        func_000016C4(g_cutscene_panel_position_state->subjects[50 + subject->pad00[8 + j]]);
                        g_cutscene_panel_position_state->subjects[50 + subject->pad00[8 + j]] = 0;
                    }
                }
            }
        }
        if (removed_ids[i]) {
            func_000016C4(g_cutscene_panel_position_state->subjects[i]);
            g_cutscene_panel_position_state->subjects[i] = 0;
        }
    }
}

/* === Path drawing === */
#define PATH_COLOR(rgb, alpha) { \
    u32 color = (rgb); \
    CombatDrawCommand *command = g_display_list_cursor++; \
    command->first = prim_cmd; \
    command->second = color | (alpha); \
}
#define TILE_WORD(hi, lo) \
    { \
        u32 high = (hi); \
        u32 low = (lo); \
        CombatDrawCommand *out = g_display_list_cursor++; \
        out->first = high; \
        out->second = low; \
    }
#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define PALETTE(address) \
    { \
        display_list->second = (u32)D_8023DF48; \
        TILE_WORD(0xFD100000, (u32)(address)); \
        TILE_WORD(0xE8000000, 0); \
        TILE_WORD(0xF5000100, 0x07000000); \
        TILE_WORD(0xE6000000, 0); \
        EMIT(0xF0000000, 0x0703C000); \
        SYNC(); \
    }
#define PATH_LOAD_BLOCK(pitch, width) \
    { \
        CombatDrawCommand *packet = g_display_list_cursor++; \
        s32 columns; \
        s32 last_texel, numerator, words, denominator; \
        u32 packed; \
        packet->first = 0xF3000000; \
        words = (pitch) / 16; \
        numerator = words > 0 ? (pitch) / 16 + 2047 : 2048; \
        columns = (s16)(width); \
        last_texel = columns - 1; \
        packed = COMBAT_DRAW_FIELD(last_texel < 2047 ? last_texel : 2047, 12, 12) | 0x07000000U; \
        denominator = columns / 16; \
        if (denominator > 0) \
            packet->second = packed | COMBAT_DRAW_FIELD(numerator / (columns / 16), 0, 12); \
        else \
            packet->second = packed | COMBAT_DRAW_FIELD(numerator, 0, 12); \
    }
#define TILE(p, w, h, flags) \
    { \
        TILE_WORD(0xFD500000, (u32)(p)); \
        EMIT(0xF5500000, 0x07000000 | (flags)); \
        EMIT(0xE6000000, 0); \
        PATH_LOAD_BLOCK((s16)(w), (w)); \
        SYNC(); \
        TILE_WORD(0xF5400000 | COMBAT_DRAW_FIELD(((((s16)(w)) >> 1) + 7) >> 3, 9, 9), (flags)); \
        TILE_WORD(0xF2000000, COMBAT_DRAW_FIELD((((s16)(w)) - 1) * 4, 12, 12) | \
                                  COMBAT_DRAW_FIELD(((h) - 1) * 4, 0, 12)); \
    }
#define DRAW_SEGMENT(x0, y0, x1, y1, step) \
    { \
        COMBAT_DRAW_PAIR(pipe_sync, 0); \
        COMBAT_DRAW_PAIR((CUTSCENE_RECT_FIELD(x1, 12) | 0xE4000000) | CUTSCENE_RECT_FIELD(y1, 0), \
                         CUTSCENE_RECT_FIELD(x0, 12) | CUTSCENE_RECT_FIELD(y0, 0)); \
        COMBAT_DRAW_PAIR(0xE1000000, \
                         COMBAT_DRAW_FIELD(-CUTSCENE_RECT_ORIGIN(x0, (s16)(x0), step), 16, 16) | \
                             COMBAT_DRAW_FIELD(-CUTSCENE_RECT_ORIGIN(y0, y0, step), 0, 16)); \
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400); \
        COMBAT_DRAW_PAIR(pipe_sync, 0); \
    }

/* Draw boxes for mode 1 or ordinary paths otherwise, with a black pass under the style color. */
void cutscene_panel_draw_grid_paths(u8 mode)
{
    CombatDrawCommand *display_list;
    s16 inset = 4;
    PanelPositionState *state = g_cutscene_panel_position_state;
    TitleImageHeader *image = (TitleImageHeader *)state->subjects[0x208 / 4];
    /* Reuse the pitch as the point index to keep the KMC register allocation. */
    s16 pitch_or_point;
    u32 groups;
    u16 cols;
    u32 rows;
    u8 *pixels, *lookup;
    u16 pass;
    s16 slot;
    s32 origin_x, origin_y;
    u32 sentinel;
    u32 pipe_sync;
    u32 prim_cmd;

    cols = image->width;
    rows = image->height;
    pixels = image->pixels;
    display_list = g_display_list_cursor++;
    display_list->first = 0xDE000000;

    /* Slot 130 stores the palette after rows padded to eight bytes per 16 texels. */
    groups = (cols + 15U) >> 4;
    pitch_or_point = groups << 3;
    lookup = pixels + ((s16)pitch_or_point) * rows;
    PALETTE(lookup);
    TILE(pixels, pitch_or_point, 4, 0x4010);
    SYNC();
    /* Subtract the view origin in pixels while retaining the current scroll offsets. */
    origin_x = ((u8 *)g_cutscene_panel_position_state)[0x244] * 60 - D_8023DE40;
    origin_y = ((u8 *)g_cutscene_panel_position_state)[0x245] * 72 - D_8023DE44;
    pass = 0;
    sentinel = 0xFFFF;
    pipe_sync = 0xE7000000;
    prim_cmd = 0xFA000000;
    while ((s16)pass < 2) {
        s32 seg_inset, end_inset;
        /* Offset the first pass by four pixels. Both passes extend the far edges by four more. */
        if ((s16)pass == 1)
            inset = 0;
        seg_inset = inset;
        end_inset = seg_inset + 4;
        for (slot = 0; slot < 40; ++slot) {
            PathRecord *path = (PathRecord *)g_cutscene_panel_position_state->subjects[50 + slot];
            if (path == 0)
                continue;
            if (mode == 1) {
                if ((path->view.data.first_directions[0] & 15) != 15)
                    continue;
            } else {
                if ((path->view.data.first_directions[0] & 15) == 15)
                    continue;
            }
            for (pitch_or_point = 0; pitch_or_point < 16; pitch_or_point++) {
                u32 ax, ay, bx, by;
                s32 left, right, top, bottom;
                s32 pass_num = (s16)pass;
                ax = path->view.points[pitch_or_point].x;
                if (ax == sentinel)
                    break;
                bx = path->view.points[pitch_or_point + 1].x;
                if (bx == sentinel)
                    break;
                if (bx < ax) {
                    right = ax;
                    bottom = path->view.points[pitch_or_point].y;
                    left = bx;
                    top = path->view.points[pitch_or_point + 1].y;
                } else {
                    ay = path->view.points[pitch_or_point].y;
                    by = path->view.points[pitch_or_point + 1].y;
                    if (by < ay) {
                        right = ax;
                        bottom = ay;
                        left = bx;
                        top = by;
                    } else {
                        left = ax;
                        top = ay;
                        right = bx;
                        bottom = by;
                    }
                }
                left = left - origin_x + seg_inset;
                top = top - origin_y + seg_inset;
                right = right - origin_x + end_inset;
                bottom = bottom - origin_y + end_inset;
                /* Cull fully outside the view and allow one pixel of overhang on clipped edges. */
                if (left > 640) continue;
                if (top > 480) continue;
                if (right < 0) continue;
                if (bottom < 0) continue;
                if (left < 0)
                    left = -1;
                if (top < 0)
                    top = -1;
                if (right > 640)
                    right = 641;
                if (bottom > 480)
                    bottom = 481;
                EMIT(pipe_sync, 0);
                if (pass_num == 0) {
                    EMIT(prim_cmd, path->alpha);
                } else {
                    /* Style selects RGB. Focus controls the low alpha byte independently. */
                    switch (path->style) {
                    case 2:
                        PATH_COLOR(0xB4000000, path->alpha);
                        break;
                    case 3:
                        PATH_COLOR(0x0062C800, path->alpha);
                        break;
                    default:
                        PATH_COLOR(0xB4B4B400, path->alpha);
                        break;
                    }
                }
                if ((left + 4 == right) & (pass_num == 0))
                    bottom -= 4;
                DRAW_SEGMENT(left * 4 + 2, top * 4, right * 4 + 2, bottom * 4, 1024);
            }
        }
        ++pass;
    }
    SYNC();
}

/* === Grid archive and sprite selection === */

/*
 * Decode scene_id from directory 0x01A8E8FE. Entry 0 contains the paragraph
 * bases and layouts. Each layout starts with the view, then subject, path,
 * area and marker records. Each loop reads a record before testing its end
 * marker, so preserve both record order and terminators when editing data.
 */
static void func_0028CA1C(s16 scene_id) {
    u32 *archive;
    u8 *buffer;
    u16 *cursor;
    s32 slot, entry;
    s32 point_count;
    u8 id;
    u16 flags = 0;

    archive = resource_dma_read(0, 0x01A8E8FE);
    /* Entries 1 to 10 fill slots 130 to 139, starting with paths, cursor and markers. */
    for (entry = 0; entry < 10; entry++) {
        u8 *image;
        buffer = resource_dma_read(0, archive[entry + 1]);
        image = resource_alloc(func_8007A7E0(buffer));
        g_cutscene_panel_position_state->subjects[0x208 / 4 + entry] = (PanelSubject *)image;
        boot_lzss_decompress(image, buffer);
        resource_free(buffer);
    }

    buffer = resource_dma_read(0, archive[0]);
    resource_free(archive);
    archive = (u32 *)buffer;
    buffer = resource_alloc(func_8007A7E0((u8 *)archive));
    boot_lzss_decompress(buffer, (u8 *)archive);
    resource_free(archive);
    /* Offsets are byte distances from the decompressed base. Discard the low bit. */
    cursor = (u16 *)(buffer + (((u16 *)buffer)[0] & 0xFFFE));
    for (id = 0; id < 47; id++) {
        /* Keep only the low byte of each of the 47 paragraph base words. */
        D_8023E5A0[id] = *cursor++;
    }
    /* Offset index scene_id + 1 locates the first halfword of the selected layout. */
    cursor = (u16 *)(buffer + (((u16 *)buffer)[scene_id + 1] & 0xFFFE));
    /* Six halfwords narrow to left, top, right, bottom, origin column and origin row. */
    ((u8 *)g_cutscene_panel_position_state)[0x240] = *cursor++;
    ((u8 *)g_cutscene_panel_position_state)[0x241] = *cursor++;
    ((u8 *)g_cutscene_panel_position_state)[0x242] = *cursor++;
    ((u8 *)g_cutscene_panel_position_state)[0x243] = *cursor++;
    ((u8 *)g_cutscene_panel_position_state)[0x244] = *cursor++;
    ((u8 *)g_cutscene_panel_position_state)[0x245] = *cursor++;
    /* Seed cursor coordinates five columns and three rows beyond the view origin. */
    ((s32 *)g_cutscene_panel_position_state)[0x230 / 4] = (((u8 *)g_cutscene_panel_position_state)[0x244] + 5) * 60;
    ((s32 *)g_cutscene_panel_position_state)[0x234 / 4] = (((u8 *)g_cutscene_panel_position_state)[0x245] + 3) * 72;
    /* Skip one more halfword before reading the first subject. */
    cursor++;

    /* Subjects run to 0xFFFE. Slot order also determines which overlapping hit wins. */
    slot = 0;
    do {
        PanelSpriteSubject *sprite = resource_alloc(sizeof(PanelSpriteSubject));
        PanelSubject *subject;
        g_cutscene_panel_position_state->subjects[slot] = (PanelSubject *)sprite;
        subject = &sprite->subject;
        subject->pad00[1] = 255;
        /* Read column, row, signed ID, sprite variant, group bits and two label indices. */
        subject->pad00[4] = *cursor++;
        subject->pad00[5] = *cursor++;
        subject->field2C = *cursor++;
        subject->pad00[6] = *cursor++;
        subject->pad00[0] = (*cursor++ >> 12) & 7;
        subject->pad00[2] = *cursor++;
        subject->pad00[3] = *cursor++;
        /*
         * Each link pairs a path index at +8 with a key at +0x14.
         * Both arrays have 12 entries. Keep indices below 40 to stay
         * within the path slots. The loader checks neither limit.
         */
        subject->pad00[7] = *cursor++;
        func_0002CD70(subject->pad00 + 8, 255, 12);
        func_0002CD70(subject->pad00 + 20, 255, 24);
        sprite->sprite = 0;
        sprite->pixels = 0;
        for (entry = 0; entry < subject->pad00[7]; entry++) {
            subject->pad00[8 + entry] = *cursor++;
            ((u16 *)(subject->pad00 + 20))[entry] = *cursor++;
        }
        if (*cursor == 0xFFFE) {
            break;
        }
        slot++;
    } while (slot < 50);
    cursor++;

    /* Paths run to 0xFFFD. The two bytes after CutscenePathPoints hold alpha and style. */
    slot = 0;
    do {
        u8 *path;
        g_cutscene_panel_position_state->subjects[50 + slot] = (PanelSubject *)(path = resource_alloc(0x82));
        path[0x80] = 255;
        entry = *cursor++;
        /* The first word supplies style in its high byte. The next supplies the cell count. */
        path[0x81] = entry >> 8;
        point_count = (u8)*cursor++;
        entry = 0;
        func_0002CD70(((CutscenePathPoints *)path)->columns, 255, 16);
        func_0002CD70(((CutscenePathPoints *)path)->rows, 255, 16);
        func_0002CD70(((CutscenePathPoints *)path)->first_directions, 0, 16);
        func_0002CD70(((CutscenePathPoints *)path)->second_directions, 0, 16);
        /* Each cell gives column, row and two directions. The count is not clamped to 16. */
        for (; entry < point_count; entry++) {
            u8 *point = entry + path;
            point[0x60] = *cursor++;
            point[0x70] = *cursor++;
            point[0x40] = *cursor;
            /* Retain the first full direction word before moving on to the next halfword. */
            if (entry == 0) {
                flags = *cursor;
            }
            cursor++;
            point[0x50] = *cursor++;
        }
        /*
         * Bit 8 requires event flag 12 at load time. A zero cell count
         * leaves flags unchanged from the preceding path or its initial zero.
         */
        if ((flags & 0x100) && !event_flag_test(12)) {
            resource_free(g_cutscene_panel_position_state->subjects[50 + slot]);
            g_cutscene_panel_position_state->subjects[50 + slot] = 0;
        }
        if (*cursor == 0xFFFD) {
            break;
        }
        slot++;
    } while (slot < 40);
    cursor++;

    /*
     * Areas run to 0xFFFA. Bytes 0 to 3 hold the original rectangle.
     * Clipping fills bytes 4 to 7 later. Byte 9 starts at full intensity.
     */
    slot = 0;
    do {
        u8 *area = resource_alloc(10);
        g_cutscene_panel_position_state->subjects[90 + slot] = (PanelSubject *)area;
        area[9] = 255;
        area[0] = *cursor++;
        area[1] = *cursor++;
        area[2] = *cursor++;
        area[3] = *cursor++;
        /*
         * Bits 12 to 14 select a focus group and image slot 133 + selector.
         * Only selectors 0 to 6 address images loaded above.
         */
        area[8] = (*cursor++ >> 12) & 7;
        if (*cursor == 0xFFFA) {
            break;
        }
        slot++;
    } while (slot < 10);
    cursor++;

    /* Marker groups run to 0xFFFC. Each triple supplies column, row and direction. */
    entry = 0;
    do {
        u8 *marker;
        g_cutscene_panel_position_state->subjects[100 + entry] = resource_alloc(0x65);
        marker = (u8 *)g_cutscene_panel_position_state->subjects[100 + entry];
        bzero(marker, 0x65);
        marker[0x64] = 255;
        for (slot = 0; slot < 20; slot++) {
            marker[slot] = *cursor++;
            marker[20 + slot] = *cursor++;
            marker[80 + slot] = *cursor++;
            /* Direction zero ends the group. A zero first direction leaves a vacant slot. */
            if (marker[80 + slot] == 0) {
                if (!slot) {
                    resource_free(g_cutscene_panel_position_state->subjects[100 + entry]);
                    g_cutscene_panel_position_state->subjects[100 + entry] = 0;
                }
                break;
            }
        }
        if (*cursor == 0xFFFC) {
            break;
        }
        entry++;
    } while (entry < 10);

    resource_free(buffer);
    func_0028C014();
}

/*
 * Load missing sprites for surviving subjects. The origin arguments are
 * unused. Class substitutions affect the sprite lookup only. The subject
 * keeps its original ID for paragraph and name lookups.
 */
static void func_0028CFD8(u8 first, u8 second) {
    s32 slot;

    for (slot = 0; slot < 50; slot++) {
        PanelSpriteSubject *record = (PanelSpriteSubject *)g_cutscene_panel_position_state->subjects[slot];
        if (record && !record->sprite) {
            u16 original = record->subject.field2C;
            s32 classId = original;
            u8 variant;
            if (classId == 0xDC) {
                classId = 0x6D;
            }
            if (classId == 0xDD) {
                classId = 0x63;
            }
            /* Only record 1 with primary class 0x53 triggers this substitution for ID 0x51. */
            if (original == 0x51 && g_player_character_records[1].record.primary_class_id == 0x53) {
                classId = 0x53;
            }
            /* Classes 0x86 and 0x71 replace the layout variant with flags 13 and 14 respectively. */
            variant = record->subject.pad00[6];
            if (classId == 0x86) {
                variant = event_flag_test(13);
            }
            if (classId == 0x71) {
                variant = event_flag_test(14);
            }
            /* Zero selects the first class key and any nonzero variant selects the second. */
            record->sprite = class_load_sprite(classId, variant, &record->pixels);
        }
    }
}
