/*
 * Descriptor 14 cutscene scripts use signed 32 bit words. The loader
 * substitutes translation entries, then func_00284288 walks commands from
 * g_cutscene_script_cursor in g_cutscene_script_stream. One saved stream
 * and cursor support continuations. D_8018F1A4 instead marks a separate
 * snapshot of panel data and a script position.
 *
 * For opening choices start with 0x62 and its panel status query 0x6A.
 * For campaign gates see 0x8F (event), 0xBC (hour), 0xBD (snapshot) and
 * 0xBE (Chaos Frame band). Command 0xB6 changes Chaos Frame. Keep grants
 * and adjustments out of blocks that repeat while waiting for input.
 *
 * Word zero of each command is the opcode. In the notes below a1 is the
 * first word after it, a2 the second, and so on. Preserve skipped operands,
 * the block markers and the final scene tag when editing a stream.
 */
#include "game/dispatch_edges.h"
#include "game/battle_panel_record.h"
#include "game/boot_memory_copy.h"
#include "game/chapter_card.h"
#include "game/cutscene_audio_envelope.h"
#include "game/cutscene_dialogue_handlers.h"
#include "game/cutscene_panel_timestamp.h"
#include "game/cutscene_panels.h"
#include "game/cutscene_scene.h"
#include "game/dispatch_transform.h"
#include "game/loader_scene.h"
#include "game/resource_arena.h"
#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"

typedef float f32;

static s32 g_cutscene_script_cursor = 0;
static volatile s32 D_8022A954 = 0;
static s32 *g_cutscene_script_stream = 0;
static s32 *g_cutscene_saved_script_stream = 0;
u8 D_8022A960 = 0;
static u8 s_pad_8022A964[12] = { 0 };
DispatchEdges *g_cutscene_dispatch_state = 0;
CutsceneSceneManager *g_cutscene_scene_manager = 0;
DispatchScissor *D_8022A978 = 0;
s16 *D_8022A97C = 0;
u8 D_8022A980 = 0;
u8 D_8022A981 = 0;
float D_8022A984 = 0.0f;
float D_8022A988 = 0.0f;
float D_8022A98C = 0.0f;
s32 D_8022A990 = 0;
s16 D_8022A994 = 1;
u8 D_8022A996 = 0;
u8 D_8022A997 = 0;
u8 D_8022A998 = 0;
u8 D_8022A999 = 0;
u8 D_8022A99A = 3;
static u8 s_pad_8022A99C[4] = { 0 };

static CombatDrawCommand s_setup_8022A9A0[10] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3001402, 0x00000C00 },
    { 0xE3000D01, 0x00020000 },
    { 0xE3001001, 0x00000000 },
    { 0xE2001E01, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xDF000000, 0x00000000 },
};
s32 D_8022A9F0[][2] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00000404 },
    { 0xE200001C, 0x00504240 },
    { 0xFC11FE23, 0xFFFFF3F9 },
    { 0xDE000000, (u32)s_setup_8022A9A0 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_8022AA40[10] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00200004 },
    { 0xE200001C, 0x00552048 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xDE000000, (u32)s_setup_8022A9A0 },
    { 0xDF000000, 0x00000000 },
};
s32 D_8022AA90[][2] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00000004 },
    { 0xE200001C, 0x00504240 },
    { 0xFCFF97FF, 0xFF2FFFFF },
    { 0xDE000000, (u32)s_setup_8022A9A0 },
    { 0xDF000000, 0x00000000 },
};
s32 D_8022AAE0[][2] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00100000 },
    { 0xE7000000, 0x00000000 },
    { 0xFC62FE03, 0x2F0D73FD },
    { 0xE200001C, 0x0C184240 },
    { 0xDF000000, 0x00000000 },
};
s32 D_8022AB18[][2] = {
    { 0xE7000000, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xD9FFFFFF, 0x00000404 },
    { 0xDE000000, (u32)D_8022AAE0 },
    { 0xDE000000, (u32)s_setup_8022A9A0 },
    { 0xDF000000, 0x00000000 },
};
s32 D_8022AB48[][2] = {
    { 0xE7000000, 0x00000000 },
    { 0xDE000000, (u32)D_8022A9F0 },
    { 0xE200001C, 0x005041C8 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xDF000000, 0x00000000 },
};
static u8 s_pad_8022AB78[8] = { 0 };

extern u16 D_80196F60[];
extern u16 D_800E8100;
extern u16 D_8018F1A0;
extern void *D_8018F1A4;
extern u8 D_8018FC19;
extern u8 g_chaos_frame;
extern u8 D_801976DA;
extern u16 g_stage_clock_hour;
extern s32 D_801CEAB0;
extern s8 D_801CFC70;
extern s32 D_801D06F4;
extern f32 D_801D0718;
extern f32 D_801D0768;
extern s32 D_801D07D0;
extern s32 D_801D07D8;
extern f32 D_801D0814;
extern s8 D_8022AC80;
extern s8 *D_800C47F0;
extern u16 D_800C4B28;
extern u8 D_80197778[];
extern u8 D_801936A8;

u32 resource_read_header_size(u32);
void *resource_dma_read(void *, unsigned int);
void *resource_free(void *);
u32 func_0000ABE0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);
void *resource_alloc(u32 size);
void func_00019e10(void);
void func_00019fc0(void);
void func_0001a050(void);
void chaos_frame_adjust(s8);
s32 event_flag_test(s16);
void story_event_free_programs(void);
s32 story_event_resume_dispatch(void);
void story_event_reload_programs(void);
void cutscene_init_descriptor_12_once(void);
s32 func_0026285C(void *, u16);
void cutscene_sound_handle_request(s32, s32, s32);
void func_002831E0(s32, s32);
void cutscene_sound_apply_gated_channel_command(s32, s32);
void cutscene_sound_set_channel_params(s32, s32, s32, s32);
void cutscene_script_timer_start(void);
s32 cutscene_script_timer_get_elapsed(void);
void cutscene_script_timer_clear(void);
void func_00283740(void);
void cutscene_fade_start(s32, s32, s32, s32, s32, s32);
void cutscene_fade_stop(void);
s32 cutscene_fade_get_remaining(void);
void cutscene_enable_script_only_update(void);
void func_0029A4C0(s32 *);
s32 func_0029A7C4(u8, s32, s32, s32, s32, s32, s32, s32, s32);
void func_0029AC44(s32);
void func_0029AF24(void);
void func_0029B78C(s32 *);
void func_0029B9E0(s32);
void func_0029BA80(s32, s32, s32, s32, s32, s32, s32, s32, s32);
s32 func_0029BDC4(s32);
s32 func_0029C19C(void);
void func_0029C5A0(s32, s32);
void func_0029D790(s32, s32, s32, s32, f32, f32, f32, u8, u8);
void func_0029DEC8(s32, f32, s32);
s32 cutscene_actor_get_pose_opcode(s32);
s32 func_0029FF74(s32);
void func_002A053C(s32);
u8 func_002A05DC(s32);
void cutscene_actor_free(s32);
s32 func_002A08C0(s32, s32, s32, s32, f32, f32, f32, s32, s32);
void cutscene_start_actor_motion(s32, f32, f32, f32, f32, s32, s32);
s32 cutscene_actor_get_motion_remaining(s32);
void func_002A1610(s32, f32, f32, f32);
void cutscene_actor_set_alpha(s32, s32);
void func_002A2C78(void);
void *func_002A7010(s32, f32, f32, f32);
s32 func_002861C8_find(s32, s32 *);
void cutscene_chapter_card_start_fade(void);
void cutscene_panel_select_three_framebuffers(void);
void cutscene_panel_select_two_framebuffers(void);
void cutscene_panel_init_subject_grid(void);
void cutscene_panel_free_subject_grid(void);
void cutscene_panel_set_grid_focus_mode(u8);
void cutscene_panel_set_cursor_suppression(s32);
s32 cutscene_panel_cursor_hit_is_not_ready(void);
void cutscene_panel_set_cursor_hit_state(s32);
void cutscene_panel_bounds_start(s32, s32, s32, s32, s32, s32);
s32 cutscene_panel_bounds_is_active(void);
void func_002AE4DC(void);
void cutscene_camera_start_transform(f32, f32, f32, f32, s32);
s32 cutscene_camera_get_transform_remaining(void);
s32 cutscene_actor_set_battle_pose(s32, s32, s32, s32, s32, s32, u8, u8);
s32 cutscene_actor_is_battle_pose_pending(s32);
void func_002AF3EC(s32, s32);
void func_002AF5C4(void);
void cutscene_start_roster_entry_motion(s32);
s32 cutscene_camera_get_reset_remaining(void);
void cutscene_set_battle_handoff_state(s32);
s32 func_002B1014(void);
s32 cutscene_place_filtered_battle_roster(s32, s32, s32);
s32 cutscene_actor_get_battle_side_code(s32);
void cutscene_init_battle_context(s32);
void cutscene_panel_load_slot_section(s32, s32);
void func_002B19D8(s32);
s32 cutscene_actor_get_alignment_profile(s32);
void cutscene_swap_actor_by_class(s32, s32);
void cutscene_swap_actor_by_formation_cell(s32, s32);
void func_002B20C4(s32, s32);
void cutscene_replace_side_one_with_squad_30(s32);
void cutscene_start_filtered_roster_motion(s32);
s32 cutscene_has_roster_motion_states(void);
void cutscene_swap_actor_by_side_one_member(s32, s32);
void cutscene_panel_close_or_destroy(u8, s32);
void cutscene_scissor_start(s32, s32, s32, s32, s32, s32);
s32 cutscene_scissor_is_moving(void);
void func_002B3798(u8, u8, u8);
s32 func_002B38A0(void);
void func_002B4104(void);
void func_002B4B88(void);
void func_002B4D58(s32, s32, s32, s32, s32, s32, s32);
s32 func_002B4FA0(void);
void func_002B56A8(s32, s32);
void func_002B578C(s32, s32, s32);
void func_002B5AA8(s32, s32, s32, s32, s32, s32, s32, s32, s32);
s32 func_002B5D58(void);
void func_002B64AC(s32, s32, s32, s32, s32, s32, s32, s32, s32);
void func_002B6CD0(u8, s32, s32, s32, s32, s32, s32, s32, s32, s32);
void func_002B6E30(u8, s32, s32, s32);
s32 func_002B88C8(s16, s16);
void story_event_start_group_at_step(short a, s32 b, s32 c);
void story_event_set_context_halfword_08(short a);
s16 cutscene_panel_event_index_for_line(s32 line);
void cutscene_panel_snap_slot_to_target(u8 slot);

static s32 func_002861C8(s32 *nesting, s32 cursor, s32 *stream, s32 value,
                  s32 skip, s32 scan_mode);
static s32 func_002861C8_scan(s32 *stream, s32 cursor, s32 nesting, s32 mode);
static s32 func_002864F8(s32 mask);

/* === Scene tags and script lifetime === */
/*
 * Return zero only for a live current stream with no saved stream.
 * The input dispatcher uses that condition to allow continuation 2.
 */
s32 cutscene_script_is_missing_or_nested(void)
{
    if (g_cutscene_saved_script_stream == 0) {
        return g_cutscene_script_stream == 0;
    }
    return 1;
}

/*
 * Read primary directory entry index and inspect its last complete
 * decoded word. Return a negative scene ID for a recognized tag, or
 * zero to leave the dispatcher's requested scene in effect. This probe
 * frees its buffers and does not install a script stream.
 */
s32 func_00283E14(s32 index)
{
    s32 *table;
    s32 resource;
    s32 decoded_size;
    s32 *decoded;
    s32 tag;
    s32 adjusted_size;

    table = resource_alloc_tree_scan(resource_read_header_size(0x019A8804));
    resource_dma_read(table, 0x019A8804);
    resource = table[index];
    resource_free(table);

    table = resource_alloc_tree_scan(resource_read_header_size(resource));
    resource_dma_read(table, resource);
    decoded_size = (s32)func_0000ABE0((const u8 *)table);
    decoded = resource_alloc_tree_scan(decoded_size);
    boot_lzss_decompress((u8 *)decoded, (const u8 *)table);

    /*
     * Bias negative sizes before shifting to truncate division by four
     * toward zero. The final index assumes at least one complete word.
     */
    if (decoded_size >= 0) {
        adjusted_size = decoded_size;
    } else {
        adjusted_size = decoded_size + 3;
    }
    tag = decoded[(adjusted_size >> 2) - 1];
    resource_free(table);
    resource_free(decoded);

    /* The high byte must be 0xFF. The middle two bytes do not affect routing. */
    if ((tag & 0xFF000000) != 0xFF000000) {
        return 0;
    }

    /*
     * Tags 1, 3, 4, 5 and 6 also write 0x18 to BattleClashDescriptor.hour
     * at +2. Opcode 0xBC reads the separate stage clock. Tag 3 resolves to
     * -5, which has no registration arm in cutscene_dispatch_scene_request.
     */
    switch (tag & 0xFF) {
    case 1:
        D_801976DA = 0x18;
        return -3;
    case 2:
        return -6;
    case 3:
        D_801976DA = 0x18;
        return -5;
    case 4:
        D_801976DA = 0x18;
        return -4;
    case 5:
        D_801976DA = 0x18;
        return -7;
    case 6:
        D_801976DA = 0x18;
        return -8;
    case 7:
        return -9;
    case 8:
        return -10;
    }
    return 0;
}

/*
 * Load word key table[selector], decode the resource and begin at word
 * zero. A fresh primary load discards both streams. A continuation can
 * save one return position, even across successive continuation loads.
 */
void cutscene_script_load(s32 selector, s32 continuation)
{
    u32 *table;
    u32 resource;
    u8 *compressed;
    u32 decoded_size;
    u32 word_count;
    u32 index;
    u32 *word;
    u32 mask;
    u32 tag;
    u16 *translations;
    u32 frame_padding[2];

    (void)frame_padding;

    /* Primary directory 0x019A8804 also supplies the scene tag probe. */
    if (continuation == 0) {
        table = resource_dma_read(0, 0x019A8804);
        if (g_cutscene_script_stream != 0) {
            resource_free(g_cutscene_script_stream);
        }
        if (g_cutscene_saved_script_stream != 0) {
            resource_free(g_cutscene_saved_script_stream);
        }
        g_cutscene_saved_script_stream = 0;
    } else {
        /*
         * If both streams exist, replace the current continuation and keep
         * the original return point. Otherwise save the global cursor and
         * current pointer, even if that pointer is null.
         */
        if ((g_cutscene_saved_script_stream != 0) && (g_cutscene_script_stream != 0)) {
            resource_free(g_cutscene_script_stream);
        } else {
            D_8022A954 = g_cutscene_script_cursor;
            g_cutscene_saved_script_stream = g_cutscene_script_stream;
        }
        table = resource_dma_read(0, 0x0189099E);
    }

    /* The selected directory must contain this index. No entry count is checked. */
    resource = table[selector];
    compressed = resource_alloc(resource_read_header_size(resource));
    resource_dma_read(compressed, resource);
    decoded_size = func_0000ABE0(compressed);
    g_cutscene_script_stream = resource_alloc(decoded_size);
    boot_lzss_decompress((u8 *)g_cutscene_script_stream, compressed);
    resource_free(compressed);
    resource_free(table);

    /* Scan all complete words, including operands, before interpreting them. */
    word_count = decoded_size >> 2;
    index = 0;
    if (word_count != 0) {
        mask = ~0xFF;
        tag = 0x08880000;
        translations = D_80196F60;
        word = (u32 *)g_cutscene_script_stream;
        do {
            u32 value = *word;
            index++;
            /*
             * 0x088800xx selects unsigned halfword xx. A table value
             * of 0xFFFF becomes 65535 in the stream, distinct from -1.
             */
            if ((value & mask) == tag) {
                *word = translations[value & 0xFF];
            }
            word++;
        } while (index < word_count);
    }
    g_cutscene_script_cursor = 0;
}

/* Release the current stream and reset its cursor. Leave the saved stream intact. */
void cutscene_script_clear(void)
{
    resource_free(g_cutscene_script_stream);
    g_cutscene_script_stream = 0;
    g_cutscene_script_cursor = 0;
}

/* Release both streams and reset the current cursor. The saved cursor word is untouched. */
void cutscene_script_free_all(void)
{
    resource_free(g_cutscene_script_stream);
    resource_free(g_cutscene_saved_script_stream);
    g_cutscene_script_stream = 0;
    g_cutscene_saved_script_stream = 0;
    g_cutscene_script_cursor = 0;
}

/* Release the current buffer before loading selector as a fresh primary script. */
void cutscene_script_reload(int selector)
{
    resource_free(g_cutscene_script_stream);
    g_cutscene_script_stream = 0;
    cutscene_script_load(selector, 0);
}

/* Start selector in the continuation directory using the single return slot. */
void cutscene_script_load_continuation(int selector)
{
    cutscene_script_load(selector, 1);
}

/*
 * Release the current stream and restore the saved pointer and word
 * cursor. With no saved pointer this leaves the current stream null.
 * The saved cursor is still copied.
 */
void cutscene_script_pop(void)
{
    s32 saved_cursor;
    s32 *saved_stream;

    resource_free(g_cutscene_script_stream);
    saved_cursor = D_8022A954;
    saved_stream = g_cutscene_saved_script_stream;
    g_cutscene_script_stream = 0;
    g_cutscene_script_cursor = 0;
    g_cutscene_saved_script_stream = 0;
    g_cutscene_script_cursor = saved_cursor;
    g_cutscene_script_stream = saved_stream;
}

/* === Word interpreter === */
/* KMC keeps the scaled cursor as the left operand of the address addition. */
#define SCRIPT_WORDS(stream, cursor) ((s32 *)((cursor) * 4 + (s32)(stream)))

/*
 * Execute from the published cursor. Return -1 on 0x80000001 or zero
 * on a normal yield, a script replacement or loop exhaustion. The scene
 * callbacks check exit state separately. Only explicit writes publish
 * a new cursor, so a yield can repeat the same block on the next pass.
 *
 * Queries read a1 as comparison and a2 as target. The local scan_mode
 * adds an optional third operand on success. state_scan_mode selects
 * how a miss finds its marker. Neither variable advances action opcodes.
 */
/* Each opcode consumes a variable number of words after the command. */
s32 func_00284288(void) {
    u16 code_choices[2];
    s32 *stream;
    s32 nesting;
    s32 stop_requested;
    s32 state_scan_mode;
    s32 variant_83_8b;
    s32 variant_45_ab;
    s16 args_3d;
    s16 value_bb;
    s32 command_result;
    s32 args_3f;
    s32 args_6b;
    s32 args_6c;
    s32 args_88;
    s32 args_8c;
    s32 args_9b;
    s32 args_a7;
    s32 value_aa;
    s32 next_stream_selector;
    s32 args_5;
    s32 args_6;
    s32 args_13;
    s32 args_1a;
    s32 args_29;
    void *from;
    s32 preset;
    s32 offset_33;
    void *to;
    s32 offset_47;
    void *value_80000009;
    s32 *previous_stream;
    s32 command;
    s32 first_45_ab;
    s32 args_59;
    s32 packed;
    s32 cursor_byte_offset;
    s32 second_45_ab;
    s32 cursor;
    s32 bits;
    s32 scan_mode;
    u8 value_83_8b;
    u8 stream_selector;
    s32 *args_bf;
    s32 *words;
    s32 *args_3b;
    s32 *args_3b_2;
    s32 *args_45;
    s32 *args_47;
    s32 *args_48;
    s32 *args_4a;
    s32 *args_4b;
    s32 *args_50;
    s32 *args_5f;
    s32 *args_64;
    s32 *args_69;
    s32 *args_6e;
    s32 *args_6f;
    s32 *args_70;
    s32 *args_71;
    s32 *args_7b;
    s32 *args_9c;
    s32 *args_9d;
    s32 *args_a6;
    s32 *args_ab;
    s32 *args_ae;
    u8 *state_b2;
    u8 *state_b3;
    s32 *args_b4;
    s32 *args_c2;
    s32 *args_80000009;
    s32 *args_5e;
    s32 *args_3;
    s32 *args_1b;
    s32 *args_26;
    s32 *args_2a;
    s32 *args_2c;
    s32 *args_33;
    s32 *args_3a;
    s32 *args_46;
    f32 *scene_fields;
    s32 *args_49;
    s32 *args_4d;
    s32 *args_62;
    s32 *args_63;
    s32 *args_76;
    u8 *dispatch_state;
    s32 *args_7;
    s32 *args_14;
    s32 *args_1e;
    stream = g_cutscene_script_stream;
    /* 0xFF leaves the stream in place. 0xFE requests a pop at the next boundary. */
    stream_selector = 0xFF;
    scan_mode = 0;
    cursor = g_cutscene_script_cursor;
    stop_requested = 0;
    state_scan_mode = 0;
    nesting = 0;
    /* This ceiling limits cursor arithmetic. No decoded length is checked here. */
    for (; cursor <= 0x0FFFFFFE; cursor++) {
        cursor_byte_offset = cursor * 4;
        words = (s32 *)(cursor_byte_offset + (s32)stream);
        command = words[0];
        /* A result of -100 suppresses the comparison, even if returned by a query. */
        command_result = -0x64;
        switch (command) {
        /* An unrecognized word advances by just the loop increment. */
        default: break;
        /* === Timing, dialogue and actors === */
        /* Arm a save of the following block's cursor at 0x80000000. Execution continues. */
        case 0x0:
            stop_requested = 1;
            break;
        /* Start elapsed time at zero. Issue once before a repeating 0x0E or 0xB5 query. */
        case 0x1:
            cutscene_script_timer_start();
            break;
        /* Clear the timer. Its elapsed value becomes -1. */
        case 0x2:
            cutscene_script_timer_clear();
            break;
        /*
         * Edit an existing actor. Use -1 to keep the source, animation,
         * facing or variant individually. The callee tests X and Y before
         * writing all three coordinates. With both set to -1000 in the
         * script, changing Z alone has no effect.
         */
        case 0x3:
            { f32 x, y, z;
                args_3 = SCRIPT_WORDS(stream, cursor);
                x = (f32)args_3[5] / 1000.0f;
                y = (f32)args_3[6] / 1000.0f;
                z = (f32)args_3[7] / 1000.0f;
                func_002A08C0(
                args_3[1],
                args_3[2],
                args_3[3],
                args_3[4],
                x,
                y,
                z,
                args_3[8],
                0);
                cursor += 8;
                break;
            }
        /* Close by ID. The tracker compares the supplied word and the window uses its low byte. */
        case 0x5:
            args_5 = ((&stream[cursor])[1]);
            cursor += 1;
            cutscene_dialogue_close_window(args_5);
            break;
        /* Resume the matching dialogue window by byte ID. */
        case 0x6:
            args_6 = ((&stream[cursor])[1]);
            cursor += 1;
            cutscene_dialogue_resume_window(args_6);
            break;
        /*
         * Move slot a1 from X,Z to X,Z in thousandths. Two -1000 starts
         * reuse the current position. Duration a6 of 1 jumps to the target.
         * Otherwise a7 of zero uses a6 for the step count. Nonzero a7
         * scales the count by distance. Keep the signed step count positive.
         */
        case 0x7:
            args_7 = SCRIPT_WORDS(stream, cursor);
            cursor += 7;
            cutscene_start_actor_motion(
                args_7[1],
                (f32) args_7[2] / 1000.0f,
                (f32) args_7[3] / 1000.0f,
                (f32) args_7[4] / 1000.0f,
                (f32) args_7[5] / 1000.0f,
                args_7[6],
                args_7[7]);
            break;
        /* Mode zero loads animation resource, sequence and duration. Other modes skip all three. */
        case 0x8:
            if (D_8018FC19 == 0) {
                func_002B1028(
                    words[1],
                    words[2],
                    words[3]);
            }
            cursor += 3;
            break;
        /*
         * Test for a null manager entry at +0x1BB0. Outside mode zero
         * the VM skips the query itself and reads a1 as the next command.
         */
        case 0xD:
            scan_mode = 0;
            if (D_8018FC19 != 0) {
                break;
            }
            command_result = func_002B1014();
            break;
        /* Read the current pose opcode for actor a3. */
        case 0xF:
            scan_mode = 1;
            command_result = cutscene_actor_get_pose_opcode((&stream[cursor])[3]);
            break;
        /*
         * Query window a3. A matching active window returns 0 or 2 from
         * unk8A bit zero. A miss returns 3 if D_8019EE48 has mask 2, else 1.
         */
        case 0x10:
            scan_mode = 1;
            command_result = cutscene_dialogue_query_window(words[3]);
            break;
        /* Read the remaining motion steps for actor a3, or zero without a motion. */
        case 0x11:
            scan_mode = 1;
            command_result = cutscene_actor_get_motion_remaining((&stream[cursor])[3]);
            break;
        /* Explicit no operation with no operands. */
        case 0x12:
            break;
        /* Free one actor or the first 28 slots for -1. */
        case 0x13:
            args_13 = ((&stream[cursor])[1]);
            cursor += 1;
            cutscene_actor_free(args_13);
            break;
        /*
         * Create or clear a 0x150 byte actor. Supply slot, source art,
         * animation, facing, XYZ in thousandths, field141 and selector.
         */
        case 0x14:
            args_14 = SCRIPT_WORDS(stream, cursor);
            cursor += 9;
            func_0029D790(
                args_14[1],
                args_14[2],
                args_14[3],
                args_14[4],
                (f32) args_14[5] / 1000.0f,
                (f32) args_14[6] / 1000.0f,
                (f32) args_14[7] / 1000.0f,
                /* On the target, bytes 35 and 39 are the low bytes of a8 and a9. */
                (s32) ((u8 *)args_14)[35],
                (s32) ((u8 *)args_14)[39]);
            break;
        /*
         * Turn slot a1 between facings a2 and a3 using direction a4.
         * The helper divides (a5 - a5 % 3) by the distance on a 12 phase
         * cycle. Choose distinct phases to avoid a zero divisor.
         */
        case 0x15:
            cursor += 5;
            func_0029C624(
                words[1],
                words[2],
                words[3],
                words[4],
                words[5]);
            break;
        /* Test for a pending facing change on actor a3. */
        case 0x16:
            scan_mode = 1;
            command_result = func_0029C92C((&stream[cursor])[3]);
            break;
        /* Write the dialogue tick step as a halfword. Opening a window restores the saved step. */
        case 0x1A:
            args_1a = ((&stream[cursor])[1]);
            cursor += 1;
            func_002A053C(args_1a);
            break;
        /* Fade over a1 ticks with RGB a2 to a4. Start alpha -1 reuses current alpha. a6 is target. */
        case 0x1B:
            args_1b = SCRIPT_WORDS(stream, cursor);
            cursor += 6;
            cutscene_fade_start(
                args_1b[1],
                args_1b[2],
                args_1b[3],
                args_1b[4],
                args_1b[5],
                args_1b[6]);
            break;
        /* Mode zero writes actor byte +0x13E. Slot -1 covers 28 actors. */
        case 0x1C:
            if (D_8018FC19 == 0) {
                s32 *args = SCRIPT_WORDS(stream, cursor);
                func_002AF3EC(args[1], args[2]);
            }
            cursor += 2;
            break;
        /* Apply a2 divided by D_80239350 to all three scale components of a1, or all at -1. */
        case 0x1D:
            cursor += 2;
            cutscene_actor_set_scale(words[1], words[2]);
            break;
        /* Set actor RGB from a2 through a4 to a5 through a7. a8 is duration and a9 sets draw. */
        case 0x1E:
            args_1e = SCRIPT_WORDS(stream, cursor);
            cursor += 9;
            func_0029BA80(
                args_1e[1],
                args_1e[2],
                args_1e[3],
                args_1e[4],
                args_1e[5],
                args_1e[6],
                args_1e[7],
                args_1e[8],
                args_1e[9]);
            break;
        /* A color change is active if present and elapsed differs from duration. */
        case 0x1F:
            scan_mode = 1;
            command_result = func_0029BDC4((&stream[cursor])[3]);
            break;
            break;
        /* No operands here. The next case skips three words without using them. */
        case 0x20:
            break;
        case 0x21:
            cursor += 3;
            break;
        /* The callee stores only the middle scaled value, a3, at actor offset +0x12C. */
        case 0x22:
            cursor += 4;
            func_002A1610(
                words[1],
                (f32) words[2] / 1000.0f,
                (f32) words[3] / 1000.0f,
                (f32) words[4] / 1000.0f);
            break;
        /* Read the unsigned byte at D_8019EE40 plus index a3. */
        case 0x25:
            scan_mode = 1;
            command_result = func_002A05DC(((&stream[cursor])[3])) & 0xFF;
            break;
        /* Replace a sampled path using resource, actor slot, path index and sample count. */
        case 0x26:
            args_26 = SCRIPT_WORDS(stream, cursor);
            cursor += 4;
            func_002a3bc0(
                args_26[1],
                args_26[2],
                args_26[3],
                args_26[4]);
            break;
        /* Test the sampled path pointer for slot a3. */
        case 0x27:
            scan_mode = 1;
            command_result = func_002a3efc((&stream[cursor])[3]);
            break;
        /* Pass the operand base. Slot a1 receives seven bytes in order a8, then a2 through a7. */
        case 0x28:
            func_0029B78C((s32 *)((u8 *)stream + (cursor_byte_offset + 4)));
            cursor += 8;
            break;
        /* Release the entry in field_1944 selected by a1. */
        case 0x29:
            args_29 = ((&stream[cursor])[1]);
            cursor += 1;
            func_0029B9E0(args_29);
            break;
        /* === Battle poses, cameras and actor selection === */
        /*
         * Mode 2 sets slot a1 using class a2, variant a6 and animation a3.
         * Other modes still consume six operands.
         */
        case 0x2A:
            if (D_8018FC19 == 2) {
                args_2a = SCRIPT_WORDS(stream, cursor);
                cursor += 6;
                cutscene_actor_set_battle_pose(
                    args_2a[1],
                    args_2a[2],
                    args_2a[6],
                    args_2a[3],
                    args_2a[4],
                    args_2a[5],
                    0,
                    0);
            } else {
                cursor += 6;
            }
            break;
        /*
         * Mode 2 uses a1 both as actor slot and comparison code. A match
         * still consumes a3. Other modes leave all three operands unread.
         */
        case 0x2B:
            if (D_8018FC19 != 2) {
                break;
            }
            scan_mode = 1;
            command_result = cutscene_actor_is_battle_pose_pending((&stream[cursor])[1]);
            break;
        /* In mode 2 set target offsets X,Y and scales X,Y in thousandths over a5 steps. */
        case 0x2C:
            if (D_8018FC19 == 2) {
                args_2c = SCRIPT_WORDS(stream, cursor);
                cutscene_camera_start_transform(
                    (f32) args_2c[1] / 1000.0f,
                    (f32) args_2c[2] / 1000.0f,
                    (f32) args_2c[3] / 1000.0f,
                    (f32) args_2c[4] / 1000.0f,
                    args_2c[5]);
            }
            cursor += 5;
            break;
        /* Read transform time only in mode 2. Otherwise even the comparison words are unread. */
        case 0x2D:
            if (D_8018FC19 != 2) {
                break;
            }
            command_result = cutscene_camera_get_transform_remaining();
            scan_mode = 0;
            break;
        /* Read D_801CFC70 as a signed byte, substituting 1 for negative values. */
        case 0x30:
            command_result = func_0029C19C();
            scan_mode = 0;
            break;
        /* Two RGB triples start at +4 and +0x10. Duration follows, then slot or -1 for all 20. */
        case 0x33:
            { s32 duration, slot;
                offset_33 = cursor * 4;
                from = (u8 *)stream + (offset_33 + 4);
                args_33 = (s32 *)(offset_33 + (s32)stream);
                duration = args_33[7];
                slot = args_33[8];
                to = (u8 *)stream + (offset_33 + 0x10);
                func_0029C1B8(from, to, duration, slot);
                cursor += 8;
                break;
            }
        /* Set view D_8022A778 using target XYZ, eye XYZ and field of view in thousandths. */
        case 0x35:
            func_002AF6C0((u8 *)stream + (cursor * 4 + 4));
            cursor += 7;
            break;
        /* The same seven words address D_8022A720. Only mode 2 also mirrors this view. */
        case 0x36:
            func_0029A4C0((s32 *)((u8 *)stream + (cursor * 4 + 4)));
            cursor += 7;
            break;
        /* Zero sets dispatch status 0xD7. A nonzero operand clears it and calls D_80227B80. */
        case 0x39:
            cursor += 1;
            cutscene_set_battle_handoff_state(words[1]);
            break;
        /* Supply slot, unscaled X and Y, unused Z, width, height, alpha and flags. */
        case 0x3A:
            args_3a = SCRIPT_WORDS(stream, cursor);
            cursor += 8;
            func_002B3494(
                args_3a[1],
                (f32) args_3a[2],
                (f32) args_3a[3],
                (f32) args_3a[4],
                (f32) args_3a[5],
                (f32) args_3a[6],
                args_3a[7],
                args_3a[8]);
            break;
        /*
         * Start top and bottom, end top and bottom, duration and hold.
         * Resource zero selects the panel bounds path. Other resources
         * use the scissor path. Use positive durations for interpolation.
         */
        case 0x3B:
            if (D_8022A994 == 0) {
                args_3b = SCRIPT_WORDS(stream, cursor);
                cursor += 6;
                cutscene_panel_bounds_start(
                    args_3b[1],
                    args_3b[2],
                    args_3b[3],
                    args_3b[4],
                    args_3b[5],
                    args_3b[6]);
            } else {
                args_3b_2 = SCRIPT_WORDS(stream, cursor);
                cursor += 6;
                cutscene_scissor_start(
                    args_3b_2[1],
                    args_3b_2[2],
                    args_3b_2[3],
                    args_3b_2[4],
                    args_3b_2[5],
                    args_3b_2[6]);
            }
            break;
        /* Poll the same bounds or scissor transition. A held final rectangle can be complete. */
        case 0x3C:
            if (D_8022A994 == 0) {
                command_result = cutscene_panel_bounds_is_active() & 0xFF;
            } else {
                command_result = cutscene_scissor_is_moving();
            }
            scan_mode = 0;
            break;
        /* Reset the transform over the signed low half of a1. Zero requests a computed duration. */
        case 0x3D:
            args_3d = (((s16 *)(&stream[cursor]))[3]);
            cursor += 1;
            cutscene_camera_start_transform_reset(args_3d);
            break;
        /* Compare the signed halfword remaining on the transform reset. */
        case 0x3E:
            command_result = (s16)cutscene_camera_get_reset_remaining();
            scan_mode = 0;
            break;
        /* Initialize roster movement using a1. Its state pointer is queried by 0x40 and 0xA5. */
        case 0x3F:
            args_3f = ((&stream[cursor])[1]);
            cursor += 1;
            cutscene_start_roster_entry_motion(args_3f);
            break;
        /* Test whether the manager still owns the actor state array. */
        case 0x40:
            command_result = cutscene_has_roster_motion_states();
            scan_mode = 0;
            break;
        /*
         * Select scene actors from the battle roster. For the initial side
         * tests a1 applies to side one and a2 to the other side. Use -1 for
         * any row on that side, -2 for flag 9 or 0 to reject that side.
         * The fallback compares both class filters in order and clears the
         * one matched. Scenes -3 and -10 also check the roster exclusion
         * rule unless the launch bit 0x4000 set D_8022A7F0 to 1.
         */
        case 0x45:
            args_45 = SCRIPT_WORDS(stream, cursor);
            first_45_ab = args_45[1];
            second_45_ab = args_45[2];
            variant_45_ab = 0;
            goto dispatch_45_ab;
        /* Create an edge sprite with byte slot, kind, sub, mode, X, Y, layer, time and flags. */
        case 0x46:
            args_46 = SCRIPT_WORDS(stream, cursor);
            cursor += 9;
            func_0029A7C4(
                ((u8 *)args_46)[7],
                args_46[2],
                args_46[3],
                args_46[4],
                args_46[5],
                args_46[6],
                args_46[7],
                args_46[8],
                args_46[9]);
            break;
        /* Mode 2 mirrors the three unscaled floats also written to manager offsets 4, 8 and 12. */
        case 0x47:
            if (D_8018FC19 == 2) {
                D_801D0768 = (f32) words[1];
                D_801D0718 = (f32) words[2];
                D_801D0814 = (f32) words[3];
            }
            offset_47 = cursor * 4;
            cursor += 3;
            scene_fields = (f32 *)g_cutscene_scene_manager;
            args_47 = (s32 *)(offset_47 + (s32)stream);
            scene_fields[1] = (f32) args_47[1];
            scene_fields[2] = (f32) args_47[2];
            scene_fields[3] = (f32) args_47[3];
            break;
        /* Set alpha from the low byte of a2. Actor slot -1 covers 28 entries. */
        case 0x48:
            args_48 = SCRIPT_WORDS(stream, cursor);
            cursor += 2;
            cutscene_actor_set_alpha(args_48[1], args_48[2]);
            break;
        /* === Route display, input and resources === */
        /*
         * Build a ribbon from slot, group, entry, percent, selected point,
         * tip, color, extended and shade. A point other than -1 takes
         * priority over percent. Extended ribbons finish growing here.
         * The ribbon pointer array starts at the manager's scores field.
         * Use this storage only in the corresponding scene context.
         */
        case 0x49:
            args_49 = SCRIPT_WORDS(stream, cursor);
            cursor += 9;
            func_002B5AA8(
                args_49[1],
                args_49[2],
                args_49[3],
                args_49[4],
                args_49[5],
                args_49[6],
                args_49[7],
                args_49[8],
                args_49[9]);
            break;
        /* Update the selected point if supplied, otherwise the percent. -1 leaves a field alone. */
        case 0x4A:
            args_4a = SCRIPT_WORDS(stream, cursor);
            cursor += 3;
            func_002B578C(
                args_4a[1],
                args_4a[2],
                args_4a[3]);
            break;
        /* Remove ribbon a1 or all 20 for -1. A value of 1 in a2 delays removal. */
        case 0x4B:
            args_4b = SCRIPT_WORDS(stream, cursor);
            cursor += 2;
            func_002B56A8(args_4b[1], args_4b[2]);
            break;
        /* Query the growing field. The ribbon at a3 must exist. */
        case 0x4C:
            scan_mode = 1;
            command_result = func_002B57C4(words[3]);
            break;
        /* Set left, top, right, bottom, field10, field12, limit and mode. a9 is unused. */
        case 0x4D:
            args_4d = SCRIPT_WORDS(stream, cursor);
            cursor += 9;
            func_002B64AC(
                args_4d[1],
                args_4d[2],
                args_4d[3],
                args_4d[4],
                args_4d[5],
                args_4d[6],
                args_4d[7],
                args_4d[8],
                args_4d[9]);
            break;
        /* True while bounds exist and current is at most the limit. */
        case 0x4E:
            command_result = func_002B5D58();
            scan_mode = 0;
            break;
        /* Take the low bytes of mode, duration and value. The helper resets elapsed time. */
        case 0x50:
            args_50 = SCRIPT_WORDS(stream, cursor);
            cursor += 3;
            func_002B3798(
                ((u8 *)args_50)[7],
                ((u8 *)args_50)[11],
                ((u8 *)args_50)[15]);
            break;
        /* Compare duration as 0 for zero, -1 for -1, or 1 for every other value. */
        case 0x54:
            command_result = func_002B38A0();
            scan_mode = 0;
            break;
        /* Process input for bounded movement and mode changes while active. */
        case 0x55:
            func_002B4104();
            break;
        /* Use the first forward marker on later comparison failures in this invocation. */
        case 0x56:
            state_scan_mode = 1;
            break;
        /*
         * With mask a3 nonzero, compare against zero for any matching input.
         * A zero mask returns the entire routed button word instead.
         */
        case 0x57:
            scan_mode = 1;
            command_result = func_002864F8((&stream[cursor])[3]);
            break;
        /* Replace the published cursor with the search result and yield immediately. */
        case 0x59:
            args_59 = ((&stream[cursor])[1]);
            g_cutscene_script_cursor = func_002861C8_find(args_59, stream);
            return 0;
        /* Skip one operand without dispatching a handler. */
        case 0x5C:
            cursor += 1;
            break;
        /* a3 selects the group and a1 overrides its count. The VM consumes but ignores a2. */
        case 0x5D:
            /* Indexed call inputs let KMC hoist them above the fixed-global byte store. */
            D_8022A960 = (s8) words[3];
            cursor += 3;
            func_002B0D30(words[3], words[1]);
            func_002AE4DC();
            break;
        /* Replace slot a1 using index a2 in group a3. Index -1 clears the slot. */
        case 0x5E:
            args_5e = SCRIPT_WORDS(stream, cursor);
            cursor += 3;
            func_002B0E8C(
                args_5e[1],
                args_5e[2],
                args_5e[3]);
            break;
        /* Take the signed low halves of the two XY pairs and two mode words. */
        case 0x5F:
            args_5f = SCRIPT_WORDS(stream, cursor);
            cursor += 6;
            func_002AF470(
                ((s16 *)args_5f)[3],
                ((s16 *)args_5f)[5],
                ((s16 *)args_5f)[7],
                ((s16 *)args_5f)[9],
                (s32) ((s16 *)args_5f)[11],
                (s32)((s16 *)args_5f)[13]);
            break;
        /* Reset the pose at +0x14 in a 0x64 byte row, passing a2 as the new value. */
        case 0x60:
            { s32 *args = SCRIPT_WORDS(stream, cursor);
                s32 index = args[1];
                s32 value = args[2];
                battle_pose_reset_state((struct Panel1F *)(D_801D07D0 + index * 0x64 + 0x14), value);
                cursor += 2;
            }
            break;
        /* Here a1 selects a pointer at stride 0xF8. The pose is at +0x44 in the pointed record. */
        case 0x61:
            cursor += 2;
            battle_pose_reset_state(
                (struct Panel1F *)(*(s32 *)((words[1] * 0xF8) + D_801D07D8) + 0x44),
                words[2]);
            break;
        /* === Opening choices and panel commands === */
        /*
         * Open slot a1 (0 through 13) with preset a2. The first constructor
         * handles signed values below 4 and presets 0x19 through 0x22. The
         * signed test also admits negative inputs. Both paths replace the slot.
         */
        case 0x62:
            args_62 = SCRIPT_WORDS(stream, cursor);
            preset = args_62[2];
            if (preset < 4 || (u32)(preset - 0x19) < 10U) {
                cursor += 2;
                /*
                 * For presets 0x19 through 0x1E, func_002A68C0 scores the
                 * confirmed row of a six row panel. The D_80238AA0 index is
                 * 6 * (preset - 0x19) + row. Bytes 0x24 through 0x28 of each
                 * 0x29 byte entry add to five byte totals, wrapping at 256.
                 * Preset 0x20 instead stores one of 1 through 4 at D_80193C12,
                 * the element byte of player record 1.
                 *
                 * Opening 0x1F calls func_002A4B44 immediately. It requires
                 * existing totals and frees them after granting equipment.
                 * IDs 0, 1, 2, 3 use totals 0, 1, 3, 2 respectively. Total 4
                 * does not enter the ranking. Each of four rounds chooses the
                 * highest score after subtracting 32 per earlier win for that
                 * ID. Lower IDs win ties and an ID can win repeatedly.
                 *
                 * Round j writes its winner into bits 2*j and 2*j+1 of
                 * D_801936A6. Story command 0x16 with operand 5+j uses that
                 * pair to request roster entry 0x1AE + j + 4*winner.
                 * For equal totals the winners are 0, 1, 2, 3 and the packed
                 * byte is 0xE4.
                 *
                 * To edit equipment without changing those ranks, check the
                 * four IDs at D_80239084 byte offset 8*(3*winner + j) for
                 * j = 0 to 2, then the two IDs selected by the first winner
                 * at D_802390E4 and D_802390E6. Repeated IDs increase the
                 * quantity. The grant skips 0xFFFF and adds one to each
                 * duplicate count before calling inventory_add_equipment.
                 */
                func_002A6150(args_62[1], preset);
            } else {
                cursor += 2;
                cutscene_panel_open(args_62[1], preset);
            }
            break;
        /*
         * Configure edge a1. a10 of -1 requests creation. With a9 of -1
         * use angle a7 directly, otherwise a8 selects a point on ribbon a9
         * or its first angle for -1 when the ribbon is present.
         */
        case 0x63:
            args_63 = SCRIPT_WORDS(stream, cursor);
            cursor += 0xA;
            func_002B6CD0(
                ((u8 *)args_63)[7],
                args_63[2],
                args_63[3],
                args_63[4],
                args_63[5],
                args_63[6],
                args_63[7],
                args_63[8],
                args_63[9],
                args_63[10]);
            break;
        /* Update edge bank, field44 and variant. -1 keeps the bank or field44. Reset the cursor. */
        case 0x64:
            args_64 = SCRIPT_WORDS(stream, cursor);
            cursor += 4;
            func_002B6E30(
                ((u8 *)args_64)[7],
                args_64[2],
                args_64[3],
                args_64[4]);
            break;
        /* Read the current pose program byte for edge a3. */
        case 0x65:
            scan_mode = 1;
            command_result = func_002B6EDC((&stream[cursor])[3]);
            break;
        /* Free one edge or all 30 for -1. */
        case 0x66:
            cursor += 1;
            func_0029AC44(words[1]);
            break;
        /* Set actor field +0x128 in thousandths and replace flags with 4 if a3 is nonzero, else 2. */
        case 0x69:
            args_69 = SCRIPT_WORDS(stream, cursor);
            cursor += 3;
            func_0029DEC8(
                args_69[1],
                (f32) args_69[2] / 1000.0f,
                args_69[3]);
            break;
        /*
         * Compare slot a3's status. -5 means no record and -6 means no
         * matching live content key. A cleared record may still hold zero
         * before the next input update. The opening choice handler reports
         * -1 while waiting and 0 on confirmation.
         */
        case 0x6A:
            scan_mode = 1;
            func_00283740();
            command_result = cutscene_panel_get_status((&stream[cursor])[3]);
            break;
        /* Free the slot allocations. Only this panel command accepts -1 for all 14 slots. */
        case 0x6B:
            args_6b = ((&stream[cursor])[1]);
            cursor += 1;
            cutscene_panel_free_slot(args_6b);
            break;
        /* Initialize directional edge entries for the current display dimensions. */
        case 0x6C:
            args_6c = ((&stream[cursor])[1]);
            cursor += 1;
            cutscene_edges_init(args_6c);
            break;
        /* Deactivate the edge display and process its four saved entries. */
        case 0x6D:
            func_002B4B88();
            break;
        /* === Sound, camera motion and fades === */
        /* Channel, command, sound ID. Busy channels 0 to 2 can defer command 0 as a byte ID. */
        case 0x6E:
            args_6e = SCRIPT_WORDS(stream, cursor);
            cursor += 3;
            cutscene_sound_handle_request(
                args_6e[1],
                args_6e[2],
                args_6e[3]);
            break;
        /* Send gain to one channel. Index 7 uses a separate service on the first channel. */
        case 0x6F:
            args_6f = SCRIPT_WORDS(stream, cursor);
            cursor += 2;
            func_002831E0(args_6f[1], args_6f[2]);
            break;
        /* Apply a2 to one channel or all seven unless the 0xB5 service test returns 1. */
        case 0x70:
            args_70 = SCRIPT_WORDS(stream, cursor);
            cursor += 2;
            cutscene_sound_apply_gated_channel_command(args_70[1], args_70[2]);
            break;
        /* Apply up to three parameters. -1 skips each independently. The last is divided by 128. */
        case 0x71:
            args_71 = SCRIPT_WORDS(stream, cursor);
            cursor += 4;
            cutscene_sound_set_channel_params(
                args_71[1],
                args_71[2],
                args_71[3],
                args_71[4]);
            break;
        /* Apply the mode dependent image conversion. */
        case 0x73:
            func_0029AF24();
            break;
        /* Release the line parameters installed by 0x5F. */
        case 0x75:
            func_002AF5C4();
            break;
        /*
         * Move from X,Y to X,Y with a reverse flag and duration. a3 is unused.
         * Two -1 starts read the current camera. Only axis displacements with
         * magnitude above one are divided by the duration.
         */
        case 0x76:
            args_76 = SCRIPT_WORDS(stream, cursor);
            cursor += 7;
            func_002B4D58(
                args_76[1],
                args_76[2],
                args_76[3],
                args_76[4],
                args_76[5],
                args_76[6],
                args_76[7]);
            break;
        /* Test the camera motion pointer at manager offset +0x1A4C. */
        case 0x77:
            command_result = func_002B4FA0();
            scan_mode = 0;
            break;
        /*
         * Drift actor a1 using mode, height and duration. Mode -1 derives
         * a step from target Y. Other modes use progress modulo the mode,
         * so avoid zero. Progress reaching duration frees the change first.
         */
        case 0x7B:
            args_7b = SCRIPT_WORDS(stream, cursor);
            cursor += 4;
            func_0029A59C(
                args_7b[1],
                args_7b[2],
                args_7b[3],
                args_7b[4]);
            break;
        /* Store the signed low byte as the scene layer. */
        case 0x7C:
            cursor += 1;
            g_cutscene_scene_manager->layer_1CB0 = (s8) words[1];
            break;
        /* Stop the fade, request outer slot exit and yield before any later command. */
        case 0x7D:
            cutscene_fade_stop();
            D_8022A998 = 1;
            return 0;
        /* Mark only the fade for exit and keep interpreting the block. */
        case 0x7E:
            cutscene_fade_stop();
            break;
        /* Compare remaining fade ticks. No fade and a completed fade both give zero. */
        case 0x7F:
            command_result = cutscene_fade_get_remaining();
            scan_mode = 0;
            break;
        /* === Grid and panel state === */
        /* Store the low byte of a1 in the grid halfword at +4, then run pose cleanup. */
        case 0x80:
            { s16 *record = g_cutscene_scene_manager->grid;
                u8 value = *(u8 *)(cursor * 4 + (s32)stream + 7);
                cursor++;
                record[2] = value;
                func_002A2C78();
            }
            break;
        /* Set up panel position resources and select field66 value 1. */
        case 0x82:
            cutscene_panel_init_subject_grid();
            g_cutscene_panel_params->field66 = 1;
            break;
        /*
         * Request a transition for the byte slot. Both 0x83 and 0x8B
         * require status at least -4 and content state other than 3.
         */
        case 0x83:
            value_83_8b = (((u8 *)(&stream[cursor]))[7]);
            variant_83_8b = 0;
            goto dispatch_83_8b;
        /* Run both service calls in order. Neither 0x84 nor 0x85 takes an operand. */
        case 0x84:
            func_00019e10();
            func_00019fc0();
            break;
        case 0x85:
            func_0001a050();
            break;
        /* Release panel position resources and clear field66. */
        case 0x86:
            cutscene_panel_free_subject_grid();
            g_cutscene_panel_params->field66 = 0;
            break;
        /* Query whether the panel cursor byte at +0x23C differs from 1. */
        case 0x87:
            command_result = cutscene_panel_cursor_hit_is_not_ready();
            scan_mode = 0;
            break;
        /* Set the adjacent panel cursor byte at +0x23B. */
        case 0x88:
            args_88 = ((&stream[cursor])[1]);
            cursor += 1;
            cutscene_panel_set_cursor_suppression(args_88);
            break;
        /* Use the destruction path of the shared transition handler for the low byte of a1. */
        case 0x8B:
            value_83_8b = (((u8 *)(&stream[cursor]))[7]);
            variant_83_8b = 1;
        dispatch_83_8b:
            cursor += 1;
            cutscene_panel_close_or_destroy(value_83_8b, variant_83_8b);
            break;
        /* Write the +0x23C byte tested by 0x87. */
        case 0x8C:
            args_8c = ((&stream[cursor])[1]);
            cursor += 1;
            cutscene_panel_set_cursor_hit_state(args_8c);
            break;
        /* Skip one word. The two word skip for 0x8E shares the tail of 0x95 below. */
        case 0x8D:
            cursor += 1;
            break;
        /* === Campaign flags and roster actors === */
        /*
         * Add 0xAA before narrowing to a signed flag number. A negative
         * number inverts the test of its magnitude. For example, the words
         * [0x8F, 0, 1, 9] enter the following block if flag 0xB3 is set.
         */
        case 0x8F:
            scan_mode = 1;
            command_result = event_flag_test(
                (s16) (((&stream[cursor])[3]) + 0xAA));
            break;
        /*
         * Actor a3 supplies the roster profile. The base is 3 * gender
         * plus min(alignment, 98) / 33, with a class table override.
         * A missing actor or zero class gives -1. This uses actor alignment.
         */
        case 0x90:
            scan_mode = 1;
            command_result = cutscene_actor_get_alignment_profile((&stream[cursor])[3]);
            break;
        /* Swap scene slot a1 with the first body found for the roster class match on a2. */
        case 0x92:
            if (D_8018FC19 == 2) {
                s32 *args = SCRIPT_WORDS(stream, cursor);
                cutscene_swap_actor_by_class(args[1], args[2]);
            }
            cursor += 2;
            break;
        /* Use the low byte of a1 for panel subject focus in mode 2. */
        case 0x94:
            cursor += 1;
            if (D_8018FC19 != 2) {
                break;
            }
            cutscene_panel_set_grid_focus_mode(((u8 *)words)[7]);
            break;
        /*
         * Swap by formation cell. Convert a2 from one based numbering,
         * then divide by three for the row and use the remainder for the
         * column. Only the scene bodies exchange slots.
         */
        case 0x95:
            if (D_8018FC19 == 2) {
                s32 *args = SCRIPT_WORDS(stream, cursor);
                cutscene_swap_actor_by_formation_cell(args[1], args[2] - 1);
            }
            /* Fall through: this command consumes the same two-word tail. */
        case 0x8E:
            cursor += 2;
            break;
        /*
         * Clear side one battle rows and their children and set its squad index to 30.
         * The helper takes a1 but does not use it to select a side.
         */
        case 0x96:
            if (D_8018FC19 == 2) {
                cutscene_replace_side_one_with_squad_30(*(s32 *)(cursor * 4 + (s32)stream + 4));
            }
            cursor++;
            break;
        /* Limit func_002A0680 to ticking the timer and running the VM on subsequent updates. */
        case 0x97:
            cutscene_enable_script_only_update();
            break;
        /* Stage the low byte of a1 until a block boundary. A later selector can replace it. */
        case 0x99:
            stream_selector = (((u8 *)(&stream[cursor]))[7]);
            cursor += 1;
            break;
        /* Stage a pop of the single saved stream at the next boundary. */
        case 0x9A:
            stream_selector = 0xFE;
            break;
        /* Load the mesh entry selected by a1. */
        case 0x9B:
            args_9b = ((&stream[cursor])[1]);
            cursor += 1;
            func_002B19D8(args_9b);
            break;
        /* The helper writes (old & 0xFE) + a2 to actor byte +0x145. Use 0 or 1 for just bit zero. */
        case 0x9C:
            args_9c = SCRIPT_WORDS(stream, cursor);
            cursor += 2;
            func_002B20C4(args_9c[1], args_9c[2]);
            break;
        /* Set Y unless a2 is -1. Clear +0x128 and mask 1, then set mask 4. */
        case 0x9D:
            args_9d = SCRIPT_WORDS(stream, cursor);
            cursor += 2;
            func_0029C5A0(args_9d[1], args_9d[2]);
            break;
        /* Return 0 for no actor or roster index 0xFF, 1 for side zero and 2 for side one. */
        case 0xA1:
            scan_mode = 1;
            command_result = cutscene_actor_get_battle_side_code((&stream[cursor])[3]);
            break;
        /*
         * Select side one for modes below 3, side zero otherwise. Remainder
         * modulo 3 of 1 requires flag 9 and 2 excludes it.
         */
        case 0xA4:
            cursor += 1;
            cutscene_start_filtered_roster_motion(words[1]);
            break;
        /* Poll the same actor state array as 0x40. */
        case 0xA5:
            command_result = cutscene_has_roster_motion_states();
            scan_mode = 0;
            break;
        /* Swap destination a1 with the body found by member position a2 in the side one squad. */
        case 0xA6:
            args_a6 = SCRIPT_WORDS(stream, cursor);
            cursor += 2;
            cutscene_swap_actor_by_side_one_member(args_a6[1], args_a6[2]);
            break;
        /* Clear the color transition and restore RGB to 255. Slot -1 covers 30 entries here. */
        case 0xA7:
            args_a7 = ((&stream[cursor])[1]);
            cursor += 1;
            func_0029BDF8(args_a7);
            break;
        /* Start a counter at zero with a duration of 60. */
        case 0xA9:
            cutscene_start_battle_fade();
            break;
        /* Only 0 and 1 index the two codes. The lookup requires a live field_0000 pointer. */
        case 0xAA:
            code_choices[0] = 0x1009;
            code_choices[1] = 0x1005;
            value_aa = (s32)g_cutscene_scene_manager->field_0000;
            if (value_aa != 0) {
                func_0026285C((void *)value_aa, code_choices[words[1]]);
            }
            cursor += 1;
            break;
        /*
         * Reuse the class filters of 0x45 with variant 1. This skips
         * the variant zero animation offset of 0x1A in scenes -9 and -6.
         */
        case 0xAB:
            args_ab = SCRIPT_WORDS(stream, cursor);
            first_45_ab = args_ab[1];
            second_45_ab = args_ab[2];
            variant_45_ab = 1;
        dispatch_45_ab:
            cursor += 2;
            cutscene_place_filtered_battle_roster(first_45_ab, second_45_ab, variant_45_ab);
            break;
        /* Load section a2 + 13 into the panel for slot a1. */
        case 0xAE:
            args_ae = SCRIPT_WORDS(stream, cursor);
            cursor += 2;
            cutscene_panel_load_slot_section(args_ae[1], args_ae[2]);
            break;
        /* === Cards, input and campaign conditions === */
        /* Start the slot 1 card fade at alpha zero with 85 ticks and a step of 3. */
        case 0xAF:
            cutscene_chapter_card_start_fade();
            break;
        /* Prepare image slots 2 through 4. Each present image starts with width plus mask width. */
        case 0xB0:
            cutscene_chapter_card_prepare_reveal();
            break;
        /* Test reveal ticks in slots 2 through 4 only. The slot 1 fade is independent. */
        case 0xB1:
            command_result = cutscene_chapter_card_is_revealing() & 0xFF;
            scan_mode = 0;
            break;
        /*
         * Arm dispatch byte +0x840. In func_002B529C a 0x1000 press can
         * change 1 to 2, which the block boundary consumes below.
         */
        case 0xB2:
            state_b2 = (u8 *)g_cutscene_dispatch_state;
            if (state_b2 != 0) {
                state_b2[0x840] = 1;
            }
            break;
        /* Disarm the dispatch byte, including a pending value of 2. */
        case 0xB3:
            state_b3 = (u8 *)g_cutscene_dispatch_state;
            if (state_b3 != 0) {
                state_b3[0x840] = 0;
            }
            break;
        /*
         * Start or retarget the shared sound ramp. The route, gain index,
         * step and duration are separate words. The helper halves the step
         * and consults the gain table only when creating certain routes.
         */
        case 0xB4:
            args_b4 = SCRIPT_WORDS(stream, cursor);
            cursor += 4;
            cutscene_audio_envelope_start(
                args_b4[1],
                args_b4[2],
                args_b4[3],
                args_b4[4]);
            break;
        /*
         * A new 0x8000 press sets elapsed time equal to a2 by writing
         * a2 + 1 to the counter. The ordinary comparison still runs, so
         * a test for inequality fails on this press.
         */
        case 0xB5:
            if (D_800E8100 & 0x8000) {
                D_8022A990 = ((&stream[cursor])[2]) + 1;
            }
            /* fall through */
        /*
         * Compare counter minus one. After starting with 0x01, the query
         * [0x0E, 2, 30] matches at 30 elapsed ticks and above.
         */
        case 0xE:
            command_result = cutscene_script_timer_get_elapsed();
            scan_mode = 0;
            break;
        /*
         * Apply the signed low byte of a1 only without a panel snapshot.
         * chaos_frame_adjust clamps the sum to 0 through 100. For example,
         * 0xFC subtracts four and takes a value of two to zero. A saved
         * context suppresses the adjustment but still consumes a1.
         */
        case 0xB6:
            if (D_8018F1A4 == 0) {
                chaos_frame_adjust((s8) ((u8 *)words)[7]);
            }
            cursor += 1;
            break;
        /* Switch buffers and set panel field66 to 2. The helper sets D_800E7A0C to 1. */
        case 0xB7:
            cutscene_panel_select_three_framebuffers();
            g_cutscene_panel_params->field66 = 2;
            break;
        /* Select the paired buffers, clear D_800E7A0C and set panel field66 to 1. */
        case 0xB8:
            cutscene_panel_select_two_framebuffers();
            g_cutscene_panel_params->field66 = 1;
            break;
        /*
         * Resume the story and load the requested primary stream. Use 14
         * request bits here, compared with 12 in func_00282F58. Store the
         * trailer result directly without rerunning overlay registration.
         */
        case 0xBB:
            { s32 next_id;
                story_event_reload_programs();
                story_event_resume_dispatch();
                story_event_free_programs();
                value_bb = D_8018F1A0 & 0x3FFF;
                D_8022A994 = value_bb;
                D_8022AC80 = func_00283E14(value_bb);
                next_id = (s32) D_8022A994;
                resource_free(g_cutscene_script_stream);
                g_cutscene_script_stream = 0;
                cutscene_script_load(next_id, 0);
                return 0;
            }
        /*
         * The unsigned difference selects hours 6 through 17 inclusive.
         * Hours below 6 wrap above the width of 12, and 18 is excluded.
         */
        case 0xBC:
            scan_mode = 0;
            { u32 range_value = g_stage_clock_hour - 6;
                command_result = range_value < 0xCU; }
            break;
        /* Test the same saved panel pointer that blocks the 0xB6 adjustment. */
        case 0xBD:
            scan_mode = 0;
            command_result = D_8018F1A4 != 0;
            break;
        /*
         * Group the Chaos Frame byte into three bands. Values 0 through
         * 33 give 0, 34 through 67 give 1 and 68 or more give 2. Changing
         * the divisor moves both thresholds. The cap also covers bytes
         * above the adjustment limit of 100.
         */
        case 0xBE:
            command_result = (g_chaos_frame / 34) & 0xFF;
            if (command_result >= 3) {
                command_result = 2;
            }
            scan_mode = 0;
            break;
        /* === Dialogue window and actor data === */
        /*
         * Open a tracked window with 13 operand positions. a1 is the
         * byte window ID, a2 and a3 supply halfwords at +0x96 and +0x88,
         * a4 is the actor slot, and a5 and a6 are X and Y. Keep a7 in the
         * stream even though the call omits it. A nonzero low byte of a8
         * sets mask 4 in the initial window flags.
         */
        case 0xBF:
            args_bf = SCRIPT_WORDS(stream, cursor);
            packed = args_bf[11];
            bits = 0;
            /*
             * For a11 of -1 derive the value from the actor's class or art
             * lookup. Apply the a12 sign choice after resolving the default.
             */
            if (packed == -1) {
                packed = func_0029FF74(args_bf[4]);
            }
            if (args_bf[12] == 1) {
                packed = -packed;
            }
            /*
             * Only exact 1 values enable these bits. The helper translates
             * bit 0 to mask 0x20 and bit 1 to mask 0x08 in the window flags.
             */
            if (args_bf[9] == 1) {
                bits = 1;
            }
            if (args_bf[10] == 1) {
                bits |= 2;
            }
            /*
             * Mode a13 of zero packs 16*Y + X into a byte. Mode 1 sets
             * mask 0x40 and writes explicit coordinates. The helper casts X
             * to a byte before shifting, so its high byte is always zero.
             * The tracker at field_0168[28 + a4] holds three halfwords.
             */
            cursor += 0xD;
            func_002A0088(
                args_bf[1],
                args_bf[3],
                args_bf[5],
                args_bf[6],
                args_bf[8],
                args_bf[4],
                bits & 0xFF,
                args_bf[2],
                args_bf[13],
                packed);
            break;
        /*
         * Use the signed low halves for anchor and animation. The helper
         * looks for a present anchor and a nonempty side zero row with flag 9.
         */
        case 0xC2:
            args_c2 = SCRIPT_WORDS(stream, cursor);
            cursor += 2;
            func_002B88C8(((s16 *)args_c2)[3], ((s16 *)args_c2)[5]);
            break;
        /* Clear the six byte row indexed by D_801CEAB0. */
        case 0xC3:
            { u8 i = 0;
                u8 *row = (u8 *)(D_801D06F4 + D_801CEAB0 * 6);
                do {
                    row[i] = 0;
                    i++;
                } while (i < 6);
            }
            break;
        /* === Block boundaries and stream changes === */
        /*
         * A boundary yields unless a new continuation starts here. Save
         * the following word only if 0x00 armed the write. Otherwise a
         * plain yield leaves the last published cursor available to repeat.
         */
        case 0x80000000:
            next_stream_selector = stream_selector & 0xFF;
            if (stop_requested == 1) {
                g_cutscene_script_cursor = cursor + 1;
            }
            /*
             * 0xFE replaces the current stream and cursor with the saved
             * pair. This also replaces any cursor just written by 0x00.
             */
            if (next_stream_selector == 0xFE) {
                resource_free(g_cutscene_script_stream);
                { s32 previous_cursor = D_8022A954;
                    previous_stream = g_cutscene_saved_script_stream;
                    g_cutscene_script_stream = 0;
                    g_cutscene_script_cursor = 0;
                    g_cutscene_saved_script_stream = 0;
                    g_cutscene_script_cursor = previous_cursor;
                    g_cutscene_script_stream = previous_stream;
                }
            } else if (next_stream_selector != 0xFF) {
                /*
                 * The loader saves the global cursor. Restart locally at word
                 * zero after the loop increment. Nesting, scan direction and
                 * the armed save carry into the new stream in this invocation.
                 */
                cutscene_script_load(next_stream_selector, 1);
                cursor = -1;
                stream = g_cutscene_script_stream;
                stream_selector = 0xFF;
                continue;
            }
            /*
             * A value of 2 at +0x840 overrides the published cursor with
             * the 0x3039 search result. The pop path above changes only
             * globals, so local stream still holds the released address there.
             */
            dispatch_state = (u8 *)g_cutscene_dispatch_state;
            if (dispatch_state == 0) {
                return 0;
            }
            if (dispatch_state[0x840] != 2) {
                return 0;
            }
            dispatch_state[0x840] = 0U;
            g_cutscene_script_cursor = func_002861C8_find(0x3039, stream);
            return 0;
        /* Return -1 immediately without setting the slot exit request. */
        case 0x80000001:
            return -1;
            /* Its default behavior also supplies a node in KMC's balanced switch tree. */
        /* This marker guides failed comparisons. Direct execution leaves nesting unchanged. */
        case 0x80000002:
            break;
        /* Discard the current and saved streams, load primary selector a1 and yield. */
        case 0x80000003:
            { s32 next_id = words[1];
                resource_free(g_cutscene_script_stream);
                g_cutscene_script_stream = 0;
                cutscene_script_load(next_id, 0);
                return 0;
            }
        /* One operand is present even though the VM ignores it. */
        case 0x80000004:
            cursor += 1;
            break;
        /*
         * Label 0x70 lowers the panel byte only while it is at least 3.
         * The panel slot seeds 3 and the key 4 handler checks for 2.
         */
        case 0x80000005:
            if (stream[cursor + 1] == 0x70) {
                u8 value = D_8022A99A;
                if (value >= 3) {
                    D_8022A99A = value - 1;
                }
            }
            cursor++;
            break;
        /* === Launch data and descriptor 12 === */
        /*
         * Mode 2 forwards a1 to the battle helper. Other modes load
         * group a1 with no count override. cutscene_read_launch_config
         * also scans raw words for this opcode and takes the low half
         * of the next word as the environment, even in operand data.
         */
        case 0x80000006:
            if (D_8018FC19 == 2) {
                cutscene_init_battle_context(*(s32 *)(cursor * 4 + (s32)stream + 4));
            } else {
                s32 *args = SCRIPT_WORDS(stream, cursor);
                D_8022A960 = (s8)args[1];
                func_002B0D30(args[1], 0);
                func_002AE4DC();
            }
            cursor++;
            break;
        /* Launch scanning uses the low half of a1 for field_4. Execution skips it. */
        case 0x80000007:
            cursor += 1;
            break;
        /*
         * Begin a framebuffer transition with a byte mode and halfword
         * duration. Seeing this word at launch enables a 0x25800 byte buffer.
         */
        case 0x80000008:
            cursor += 2;
            func_002A44EC(((u8 *)words)[7], ((u16 *)words)[5]);
            break;
        /*
         * Initialize descriptor 12 if needed. a1 selects D_80239110 and
         * the other three values are in thousandths. Save the resulting
         * pointer for the code selection at 0xAA.
         */
        case 0x80000009:
            if (D_801CFC70 == -1) {
                cutscene_init_descriptor_12_once();
            }
            args_80000009 = SCRIPT_WORDS(stream, cursor);
            cursor += 4;
            value_80000009 = func_002A7010(
                args_80000009[1],
                (f32) args_80000009[2] / 1000.0f,
                (f32) args_80000009[3] / 1000.0f,
                (f32) args_80000009[4] / 1000.0f);
            D_801CFC70 = 2;
            g_cutscene_scene_manager->field_0000 = (u32)value_80000009;
            break;
        /*
         * Supply a command followed by four actor slots. func_0029BEF4
         * stages two pairs of unit indices and sets D_801CFC70 to 1.
         */
        case 0x8000000A:
            if (D_801CFC70 == -1) {
                cutscene_init_descriptor_12_once();
            }
            func_0029BEF4(*(s32 *)(cursor * 4 + (s32)stream + 4),
            (u8 *)stream + (cursor * 4 + 8));
            cursor += 5;
        }
        /*
         * Only queries with a nonsentinel result consume a comparison here.
         * The loop adds one to the returned index, including on a failed search.
         */
        if (command_result != -0x64) {
            cursor = func_002861C8(&nesting, cursor, stream, command_result, scan_mode, state_scan_mode);
        }
    }
    return 0;
}

/* === Signed comparisons and marker searches === */
/*
 * Test value against a2 with comparison a1. Codes 0 through 5 mean
 * equal, unequal, at least, at most, greater and less, respectively.
 * Unknown codes miss. Return the last operand on success or a marker
 * index on failure, before the interpreter's normal increment.
 */
static s32 func_002861C8(s32 *nesting, s32 cursor, s32 *stream, s32 value,
                  s32 skip, s32 scan_mode)
{
    s32 matched;
    s32 advance;

    *nesting += 1;
    matched = 0;

    switch ((u32)stream[cursor + 1]) {
    case 0:
        if (value == stream[cursor + 2]) {
            matched = 1;
        }
        break;
    case 1:
        if (value != stream[cursor + 2]) {
            matched = 1;
        }
        break;
    case 2:
        if (value >= stream[cursor + 2]) {
            matched = 1;
        }
        break;
    case 3:
        if (stream[cursor + 2] >= value) {
            matched = 1;
        }
        break;
    case 4:
        if (stream[cursor + 2] < value) {
            matched = 1;
        }
        break;
    case 5:
        if (value < stream[cursor + 2]) {
            matched = 1;
        }
        break;
    }

    /* A match retains the increased nesting. skip is 1 for a third operand, 0 otherwise. */
    if (matched != 0) {
        advance = skip + 2;
        return cursor + advance;
    }
    {
        s32 result;

        /* Search from the target word itself. Only a miss undoes this level. */
        result = func_002861C8_scan(stream, cursor + 2, *nesting, scan_mode);
        *nesting -= 1;
        return result;
    }
}

/*
 * Return the index of a 0x80000002 marker or -1 if the search fails.
 * The VM increments -1 back to zero. Both paths scan raw words, including
 * operands, without consulting a resource length.
 */
static s32 func_002861C8_scan(s32 *stream, s32 cursor, s32 nesting, s32 mode)
{
    s32 *outer;
    s32 outer_marker;
    s32 limit;
    s32 backward_marker;
    s32 offset;
    s32 current;
    s32 found;

    found = 0;
    /*
     * After 0x56 take the first forward marker, including the starting
     * word if it matches. The requested nesting count is ignored.
     */
    if (mode == 1) {
        current = cursor;
        if (current <= 0x0FFFFFFE) {
            s32 *address;

            nesting = (s32)0x80000002;
            cursor = 0x0FFFFFFE;
            address = SCRIPT_WORDS(stream, current);
            stream = address;
loop_forward:
            if (*stream != nesting) {
                current += 1;
                stream += 1;
                if (current > cursor) {
                    return -1;
                }
                goto loop_forward;
            }
            return current;
        }
        return -1;
    }

    /*
     * Normally find the next 0x80000000 boundary first, then count
     * markers backward strictly above the starting word. At depth one
     * this chooses the last marker before the boundary.
     */
    current = cursor;
    if (current <= 0x0FFFFFFE) {
        outer_marker = (s32)0x80000000;
        limit = (s32)0x80000002;
        backward_marker = 0x0FFFFFFE;
        outer = SCRIPT_WORDS(stream, current);
        do {
            offset = current * 4;
            if (*outer == outer_marker) {
                if (cursor < current) {
                    s32 *address;

                    address = (s32 *)(offset + (s32)stream);
                    stream = address;
                    while (1) {
                        if ((*stream == limit) && (++found, nesting == found)) {
                            return current;
                        }
                        current -= 1;
                        stream -= 1;
                        if (cursor >= current) {
                            return -1;
                        }
                    }
                }
                return -1;
            }
            current += 1;
            outer += 1;
            if (current > backward_marker) {
                return -1;
            }
        } while (1);
    }
    return -1;
}

/*
 * Scan from word zero for the first pair [0x80000005, value]. Return
 * the label word's index. Failure and a label at index zero both give 0.
 */
s32 func_002861C8_find(s32 value, s32 *stream)
{
    s32 cursor;

    cursor = 0;
    do {
        if ((stream[0] == (s32)0x80000005) && (stream[1] == value)) {
            return cursor;
        }
        cursor += 1;
        stream += 1;
    } while (cursor <= 0x0FFFFFFE);
    return 0;
}

/* === Input and saved panel context === */
/*
 * Return whether the sum of the two scaled stick axes is nonzero.
 * Opposite inputs can cancel. A missing controller contributes zero.
 */
s32 cutscene_stick_sum_is_nonzero(void) {
    f32 x = 0.0f;
    f32 y = x;
    if (D_800C47F0 != ((void *)0)) {
        /* Adding four and comparing as a byte excludes the entire range from -4 through 4. */
        if ((u8)(D_800C47F0[2] + 4) >= 9) {
            x = D_800C47F0[2] / 16.0f;
        }
        if ((u8)(D_800C47F0[3] + 4) >= 9) {
            y = D_800C47F0[3] / 16.0f;
        }
    }
    return (x + y) != 0.0;
}

/*
 * For 0x57, return the routed button word for mask zero. Otherwise
 * return 1 if all masked bits are clear, or 0 if any is present.
 */
static s32 func_002864F8(s32 mask) {
    s32 r;
    if (mask) {
        r = (D_800C4B28 & mask) == 0;
    } else {
        r = D_800C4B28;
    }
    return r;
}

/*
 * Start continuation 2 for an accepted input. The input dispatcher checks
 * for a current script and an empty saved stream before calling here.
 */
void cutscene_script_load_input_continuation(void) {
    cutscene_script_load(2, 1);
}

/*
 * Snapshot the published word cursor and selected PanelParameters bytes
 * in D_80197778. The panel input path can request this on mask 0x2020
 * when field64 is 1. D_8018F1A4 marks the snapshot until restoration.
 */
void cutscene_script_save_panel_context(void) {
    u8 *e;
    D_8018F1A4 = D_80197778;
    *(s32 *)D_80197778 = g_cutscene_script_cursor;
    /*
     * The two six byte groups start at +0x44 and +0x4A. The first
     * holds field18, field1A and field1C. The second includes pad1E,
     * field20 and field22. The 0x40 byte field24 buffer starts at +4.
     */
    memcpy_aligned(D_80197778 + 0x44, &g_cutscene_panel_params->field18, 6);
    memcpy_aligned(D_80197778 + 0x4A, g_cutscene_panel_params->pad1E, 6);
    memcpy_aligned(D_80197778 + 4, g_cutscene_panel_params->field24, 0x40);
    /*
     * Resolve the selected line through field1C and pass only the first
     * byte of its timestamp record to story_event_start_group_at_step before continuation 3.
     */
    e = (u8 *)cutscene_panel_get_event_timestamp(cutscene_panel_event_index_for_line(g_cutscene_panel_params->field1C));
    D_801936A8 = 0x42;
    story_event_set_context_halfword_08(-1);
    story_event_reload_programs();
    story_event_start_group_at_step(1, 0, *e);
    story_event_free_programs();
    cutscene_script_load(3, 1);
}

/*
 * After the base script is reloaded, restore its saved cursor and the
 * same three data ranges. The final continuation load saves that restored
 * position and starts selector 4 at zero.
 */
void cutscene_script_restore_panel_context(void) {
    g_cutscene_script_cursor = *(s32 *)D_80197778;
    memcpy_aligned(&g_cutscene_panel_params->field18, D_80197778 + 0x44, 6);
    memcpy_aligned(g_cutscene_panel_params->pad1E, D_80197778 + 0x4A, 6);
    memcpy_aligned(g_cutscene_panel_params->field24, D_80197778 + 4, 0x40);
    /* Process slots 10 and 11 with values 0x11 and 0x12 before clearing the snapshot. */
    cutscene_panel_open(10, 0x11);
    cutscene_panel_snap_slot_to_target(10);
    cutscene_panel_open(11, 0x12);
    cutscene_panel_snap_slot_to_target(11);
    D_8018F1A4 = 0;
    g_cutscene_panel_params->field64 = 1;
    cutscene_script_load(4, 1);
}
