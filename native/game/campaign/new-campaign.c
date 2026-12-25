#include "game/character_record.h"
#include "new_campaign_config.h"

typedef struct ArmySpan {
    u8 *destination;
    u32 length, offset;
} ArmySpan;
typedef struct MapPosition {
    u16 scroll_x, scroll_y, cursor_x, cursor_y;
} MapPosition;

extern const u8 *const lc_starting_armies[16];
extern void lc_expand_saved_name(const u8 *packed, u8 *name);
extern u8 D_801936A8, D_801936AA, g_world_map_selector, g_chaos_frame;
extern u8 g_story_flags[32], g_custom_flags[64], g_road_unlocks[5];
extern const u8 g_custom_flags_defaults[64];
#ifdef LC_EXTRA_BAG_BYTES
extern u8 g_item_inventory_extra[];
#endif
extern u8 g_location_states[13], g_mission_markers[6];
extern u16 g_event_word;
extern u32 g_player_goth;
extern MapPosition g_map_position;

static const ArmySpan spans[] = LC_SPANS;
static const u8 locations[40] = LC_LOCATIONS;

static void clear(u8 *bytes, u32 length)
{
    while (length--) *bytes++ = 0;
}

static void load_army(const u8 *army)
{
    u32 i, n;
    for (n = 0; n < sizeof(spans) / sizeof(spans[0]); n++) {
        const ArmySpan *span = &spans[n];
        for (i = 0; i < span->length; i++) span->destination[i] = army[span->offset + i];
    }
#ifdef LC_EXTRA_BAG_BYTES
    clear(g_item_inventory_extra, LC_EXTRA_BAG_BYTES);
#endif

    /* Presets contain battery names. Expand them before publishing the roster. */
    for (n = 1; n < PLAYER_CHARACTER_TABLE_COUNT; n++) {
        CharacterRecord *character = &g_player_character_records[n].record;
        u8 packed[14];
        if (!character->primary_class_id) continue;
        for (i = 0; i < 13; i++) packed[i] = character->name[i];
        packed[13] = 255;
        clear(character->name, sizeof(character->name));
        lc_expand_saved_name(packed, character->name);
    }
}

void lc_campaign_action(u16 *words, u32 operation)
{
    u32 i;
    /* An instruction in a mission or loaded save must never reset the army. */
    if (D_801936A8 != 1) return;
    if (operation == 0) {
        u16 id = words[0];
        if (id < 16 && lc_starting_armies[id]) load_army(lc_starting_armies[id]);
    } else if (operation == 1) {
        clear(g_story_flags, sizeof(g_story_flags));
#ifdef LC_CUSTOM_FLAGS
        for (i = 0; i < sizeof(g_custom_flags); i++) g_custom_flags[i] = g_custom_flags_defaults[i];
#endif
        clear(g_road_unlocks, sizeof(g_road_unlocks));
        clear(g_location_states, sizeof(g_location_states));
        clear(g_mission_markers, sizeof(g_mission_markers));
        g_player_goth = LC_GOTH;
        g_chaos_frame = LC_CHAOS;
        for (i = 0; i < sizeof(locations); i++)
            if (locations[i]) g_location_states[i / 4] |= 1U << (2 * (i % 4));
    } else if (operation == 2) {
        g_world_map_selector = 0x80 | LC_START;
        D_801936AA = LC_START;
        g_event_word = 0;
        g_map_position.scroll_x = LC_SCROLL_X;
        g_map_position.scroll_y = LC_SCROLL_Y;
        g_map_position.cursor_x = LC_CURSOR_X;
        g_map_position.cursor_y = LC_CURSOR_Y;
    }
}
