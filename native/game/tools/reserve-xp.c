#include "game/army_records.h"
#include "game/character_record.h"

typedef struct {
    char signature[8];
    u32 amount;
    u32 reserved;
} ReserveSettings;

extern const ReserveSettings lc_reserve_settings;
extern s32 award_mission_item(u16 item, s32 mode);

static int eligible(const CharacterRecord *member);
static void distribute_xp(CharacterRecord56 *roster, const SquadRecord *squads, u32 amount);

s32 lc_reserve_entry(u16 item, s32 mode)
{
    s32 result = award_mission_item(item, mode);
    distribute_xp(g_player_character_records, g_squad_records, lc_reserve_settings.amount);
    return result;
}

static int eligible(const CharacterRecord *member)
{
    return member->primary_class_id > 1 && member->level < 99 && member->hp &&
           !(member->status_flags & (CHARACTER_STATUS_SQUAD_LEADER | CHARACTER_STATUS_PETRIFIED));
}

static void distribute_xp(CharacterRecord56 *roster, const SquadRecord *squads, u32 amount)
{
    u8 active[PLAYER_CHARACTER_TABLE_COUNT];
    int index, slot;
    for (index = 0; index < PLAYER_CHARACTER_TABLE_COUNT; ++index)
        active[index] = 0;
    for (index = 0; index < SQUAD_RECORD_COUNT; ++index) {
        if (!(squads[index].flags & 1))
            continue;
        for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; ++slot) {
            u8 id = squads[index].members[slot];
            if (id < PLAYER_CHARACTER_TABLE_COUNT)
                active[id] = 1;
        }
    }
    for (index = 1; index < PLAYER_CHARACTER_TABLE_COUNT; ++index) {
        CharacterRecord56 *member = &roster[index];
        if (!active[index] && eligible(&member->record)) {
            u32 xp = member->experience + amount;
            if (xp >= 100) {
                character_apply_level_up(&member->record);
                xp = 0;
            }
            member->experience = xp;
        }
    }
}
