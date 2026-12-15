/*
 * Shared helpers for descriptor 14 scripts and their scene callbacks.
 * CutsceneSceneManager holds 14 panel slots, actor pointers and the update
 * gate. PanelSlot links a script key to a signed status. The two name
 * formatters resolve roster or squad indices into player character names.
 *
 * For a panel edit, keep the slot number separate from the content key.
 * For a fade, supply a positive signed halfword duration and byte colors.
 * The fade slot in cutscene_scene_slots.c owns interpolation and release.
 * CutsceneFadeState holds the color and alpha bytes used below.
 */
#include "common/bcopy.h"
#include "game/cutscene_launch_buffers.h"
#include "common/ob64_runtime_strings.h"
#include "game/actor_queries.h"
#include "game/battle_clash.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene.h"
#include "game/boot_archive_record.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/cutscene_panels.h"
#include "game/cutscene_scene.h"

extern u8 D_8018FC19;
extern u8 D_8022A980;

extern char *g_unique_character_names[];
extern ResourceArchiveTemplate D_8022ABA8;
extern s8 D_8022AC00[];

static const s8 D_8022A800[20] = ", the Astral Knight";
static const s8 D_8022A814[12] = " the Beast";
static const s8 s_suffix_8022A820[12] = " the Beast";
static const s8 s_suffix_8022A82C[16] = " the Steadfast";
static const s8 D_8022A83C[16] = " the Valiant";
static const s8 D_8022A84C[16] = " of the Wind";
static const s8 D_8022A85C[4] = "";
static const s8 D_8022A860[4] = "";
static const s8 D_8022A864[16] = " the Warlock";
static const s8 D_8022A874[4] = "";
static const s8 D_8022A878[20] = " the Iron Hammer";
static const s8 D_8022A88C[4] = "";
static const s8 D_8022A890[4] = "";
static const s8 D_8022A894[20] = " the Disillusioned";

extern s8 D_8022ABB8[];

/*
 * Rows correspond by index to the two byte class entries in table_002868F0.
 * Keep the 0xFF terminator in that table and a suffix for each usable row.
 */
static const s8 *name_suffixes[] = {
    D_8022ABB8, D_8022ABB8, D_8022ABB8, D_8022ABB8,
    D_8022A800, D_8022A814, s_suffix_8022A820, s_suffix_8022A82C,
    D_8022A83C, D_8022A84C, D_8022A85C, D_8022A860,
    D_8022A864, D_8022A874, D_8022ABB8, D_8022A878,
    D_8022ABB8, D_8022A88C, D_8022A890, D_8022ABB8,
    D_8022ABB8, D_8022A894,
};

typedef struct StoryOverride {
    u8 profile;
    u8 artKey;
} StoryOverride;

StoryOverride table_002868F0[] = {
    { 2, 84 }, { 2, 85 }, { 5, 86 }, { 5, 87 }, { 4, 94 },
    { 2, 95 }, { 2, 96 }, { 1, 97 }, { 1, 88 }, { 0, 89 },
    { 2, 90 }, { 3, 91 }, { 0, 92 }, { 2, 93 }, { 1, 117 },
    { 1, 118 }, { 3, 119 }, { 5, 120 }, { 1, 121 }, { 4, 122 },
    { 0, 123 }, { 1, 124 }, { 255, 255 }, { 0, 0 },
};

static s8 D_8022AC40[0x40];

void *resource_free(void *);
void *resource_alloc(unsigned int size);
void cutscene_dispatch_scene_request(s32 a, s32 b);
u32 resource_read_header_size(u32 handle);
void *resource_dma_read(void *dst, u32 handle);
u32 func_0000ABE0(const u8 *p);
void *resource_alloc_tree_scan(u32);
u32 boot_lzss_decompress(u8 *dst, const u8 *src);

/* === Scene mode and dispatch status === */
/* Set the mode byte tested by VM handlers, including the mode 2 battle commands. */
void cutscene_set_scene_mode(signed char value)
{
    D_8018FC19 = value;
}

/*
 * Read dispatch status, including 0xD7 for the battle handoff and 0xFF
 * for battle callback processing. The scene mode lives at a different address.
 */
unsigned char cutscene_get_dispatch_state_byte(void)
{
    return D_8022A980;
}

/* === Panel status and ownership === */
/*
 * VM query 0x6A takes a slot from 0 through 13. Return -5 for an empty
 * slot or -6 if its key has no live panel content. Otherwise return the
 * slot's signed status. The caller supplies a valid manager and index.
 */
s32 cutscene_panel_get_status(s32 slot)
{
    PanelSlot *record = g_cutscene_scene_manager->panel_slots[slot];
    Panel *panel;
    u8 found = 0;

    if (record == 0) {
        return -5;
    }
    /* Follow link04 from the list head. Any matching key suffices, even on another panel. */
    panel = g_panel_list->link04;
    while (panel != 0) {
        PanelContent *content = panel->content;
        if (content != 0 && content->key == record->key) {
            found = 1;
            break;
        }
        panel = panel->link04;
    }
    if (found != 0) {
        return record->status;
    }
    return -6;
}

/* Empty hook called immediately before the VM reads panel status. */
void func_00283740(void)
{
}

/*
 * VM command 0x6B releases one slot or all 14 for -1. Free the three
 * auxiliary allocations and the record, then clear the manager pointer.
 * Panel destruction has its own path through command 0x8B.
 */
void cutscene_panel_free_slot(s32 slot)
{
    u8 index = 0;
    u8 end = 14;
    u32 current;

    /* A single slot becomes a half open range with byte bounds. Neither bound is clamped. */
    if (slot != -1) {
        index = slot;
        end = slot + 1;
    }

    current = (u8)index;
    if (current < end) {
        /* Preserve the narrow comparison, then carry the word bound through the loop. */
        u32 last = end;
        do {
            PanelSlot *record = g_cutscene_scene_manager->panel_slots[current];
            ++index;
            if (record != 0) {
                /* The panel pointer at +0x0C is skipped by this cleanup. */
                resource_free(record->field10);
                resource_free(record->field08);
                resource_free(record->field04);
                resource_free((u8 *)record);
                g_cutscene_scene_manager->panel_slots[current] = 0;
            }
            current = (u8)index;
        } while (current < last);
    }
}

/* === Class lookup for dialogue === */
/*
 * Search the 0x34 byte records before the 0x38 byte records. The first
 * exact match in either array wins. A miss below 0x54 returns null.
 * At or above 0x54 the result can point directly to a name string.
 */
/* Find a persistent character by primary class ID, with the fixed name table as fallback. */
void *cutscene_find_character_by_class(s32 primary_class_id) {
    s32 character_index;
    for (character_index = 0; character_index < 100; character_index++) {
        if (g_scenario_character_records[character_index].primary_class_id == primary_class_id) {
            return &g_scenario_character_records[character_index];
        }
    }
    for (character_index = 0; character_index < 100; character_index++) {
        if (g_player_character_records[character_index].record.primary_class_id == primary_class_id) {
            return &g_player_character_records[character_index];
        }
    }
    /* Use the class ID itself as the index. There is no upper bound test here. */
    if (primary_class_id >= 0x54) {
        return g_unique_character_names[primary_class_id];
    }
    return 0;
}

/* === Fade requests === */
/*
 * Opcode 0x1B supplies duration, red, green, blue, start alpha and target
 * alpha in that order. A start of -1 samples the current alpha so a new
 * transition can continue from the last stored value.
 */
void cutscene_fade_start(s32 duration, s32 field_04, s32 field_05, s32 field_06, s32 field_0A, s32 field_09) {
    CutsceneFadeState *fade;
    if (g_cutscene_fade_state == 0) {
        g_cutscene_fade_state = resource_alloc(sizeof(*fade));
        bzero(g_cutscene_fade_state, sizeof(*fade));
        /* Scene -2 registers the fade. Resource -1 keeps the current script ID. */
        cutscene_dispatch_scene_request(-2, -1);
    } else if (g_cutscene_fade_state->state == 1) {
        /* Cancel the pending stop and register another slot using the same block. */
        g_cutscene_fade_state->state = 0;
        cutscene_dispatch_scene_request(-2, -1);
    } else {
        /* State 2 lets the existing slot take the first step on its next update. */
        g_cutscene_fade_state->state = 2;
    }
    fade = g_cutscene_fade_state;
    /* Duration narrows before it is copied to remaining. Nonpositive values skip stepping. */
    fade->duration = duration;
    fade->red = field_04;
    fade->green = field_05;
    fade->blue = field_06;
    fade->target = field_09;
    fade->remaining = fade->duration;
    if (field_0A != -1) {
        fade->start = field_0A;
        fade->alpha = field_0A;
    } else {
        /* A newly cleared block starts at alpha zero. */
        fade->start = fade->alpha;
    }
}

/* Mark state 1 for deferred slot exit. The slot exit callback frees a stopped fade. */
void cutscene_fade_stop(void) {
    if (g_cutscene_fade_state != 0) {
        g_cutscene_fade_state->state = 1;
    }
}

/*
 * Opcode 0x7F returns signed ticks remaining or zero if there is no fade.
 * A stop request by itself leaves the current count intact.
 */
int cutscene_fade_get_remaining(void) {
    if (g_cutscene_fade_state != 0) {
        return g_cutscene_fade_state->remaining;
    }
    return 0;
}

/* === Archive resources and actor updates === */
/*
 * Read archive_id as a table of word keys and decode the entry at index.
 * The caller supplies a valid index and an entry long enough to read byte 4.
 * The returned buffer survives both the directory and raw data buffers.
 */
void *cutscene_load_archive_entry(s32 archive_id, s32 index) {
    void *out = resource_alloc_tree_scan(resource_read_header_size(archive_id));
    s32 entry_id;
    s32 size;
    u8 *raw;
    resource_dma_read(out, archive_id);
    entry_id = ((s32 *)out)[index];
    size = resource_read_header_size(entry_id);
    resource_free(out);
    raw = resource_alloc_tree_scan(size);
    resource_dma_read(raw, entry_id);
    /*
     * Only bytes 2 through 4 select the archive loader. Copy its templates
     * locally so the input buffer and returned request belong to this call.
     */
    if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
        ResourceArchiveInput input = D_8022ABA8.input;
        ResourceArchiveRequest request = D_8022ABA8.request;
        input.buffer = raw;
        input.size = size;
        boot_resource_archive_load_many(&input, &request, 1);
        out = request.buffer;
    } else {
        /* The other path sizes the destination from the raw entry before decoding. */
        out = resource_alloc(func_0000ABE0(raw));
        boot_lzss_decompress(out, raw);
    }
    resource_free(raw);
    return out;
}

/*
 * Opcode 0x97 selects the short path in func_002A0680. The timer and VM
 * still run, while the normal actor, motion and camera updates are skipped.
 * An already nonzero gate is left unchanged.
 */
void cutscene_enable_script_only_update(void) {
    CutsceneSceneManager *state = g_cutscene_scene_manager;

    if (state->field_1CB1 == 0) {
        state->field_1CB1 = 1U;
    }
}

/* Clear the manager gate so the next func_002A0680 pass can run the full update. */
void cutscene_disable_script_only_update(void) {
    CutsceneSceneManager *state = g_cutscene_scene_manager;

    if (state->field_1CB1 != 0) {
        state->field_1CB1 = 0U;
    }
}

/* === Dialogue names and interpolation === */
/*
 * Resolve an actor slot through one of 20 battle roster rows. Return null
 * for a missing actor, an invalid roster index or a zero class word.
 * A successful call replaces the name in the shared D_8022AC00 buffer.
 */
s8 *cutscene_actor_format_name(int slot)
{
    QueryActor *actor = g_cutscene_scene_manager->actors[slot];
    BattleRosterRecord *record;
    int index;

    if (actor == 0) {
        return 0;
    }
    if (actor->battle_roster_index >= 20) {
        return 0;
    }
    record = &g_battle_scene_context->roster[actor->battle_roster_index];
    if (record->primary_class_id.word == 0) {
        return 0;
    }
    /*
     * The roster supplies the class for suffix matching and the member
     * index for the player name. Keep the entire result within 0x40 bytes.
     */
    bzero(D_8022AC00, 0x40);
    strcpy_0002c950((unsigned char *)D_8022AC00, g_player_character_records[record->member_index].record.name);
    /* Append every matching suffix, including repeated class rows. */
    for (index = 0; table_002868F0[index].artKey != 0xFF; index++) {
        if (table_002868F0[index].artKey == record->primary_class_id.word) {
            strcat_0002ca20((unsigned char *)D_8022AC00, (const unsigned char *)name_suffixes[index]);
        }
    }
    return D_8022AC00;
}

/*
 * Use member zero of the side zero squad for the leader's name and class.
 * Return null for class zero, otherwise return the separate 0x40 byte
 * buffer D_8022AC40. A later successful call overwrites it.
 */
s8 *cutscene_format_leader_name(void)
{
    int memberIndex = D_801971F2[g_battle_side0_source.squad_index].members[0];
    u8 classId = g_player_character_records[memberIndex].record.primary_class_id;
    int index;

    if (classId == 0) {
        return 0;
    }
    bzero(D_8022AC40, 0x40);
    strcpy_0002c950((unsigned char *)D_8022AC40, g_player_character_records[memberIndex].record.name);
    /* Only the first matching suffix is appended here. */
    for (index = 0; table_002868F0[index].artKey != 0xFF; index++) {
        if (table_002868F0[index].artKey == classId) {
            strcat_0002ca20((unsigned char *)D_8022AC40, (const unsigned char *)name_suffixes[index]);
            break;
        }
    }
    return D_8022AC40;
}

/*
 * Interpolate from start to end with signed integer truncation before
 * adding start. Step zero gives start and step duration gives end.
 * The caller must supply a nonzero duration. No step clamping occurs.
 */
int func_00283D94(int end, int start, int step, int duration)
{
    return (end - start) * step / duration + start;
}
