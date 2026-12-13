/* Adapted from accepted func_0019554C.c. Original pool selection, initialization,
 * equipment order, leader flags, name override and player-record tail remain.
 * An LS template appends one 35-byte record per follower in the same resource.
 * The unchanged constructor publishes prior members before each helper call.
 */
#include "game/character_record.h"
#include "game/army_records.h"
extern u8 lc_scenario_level;
extern const char lc_special_name[];
extern void lc_initialize(CharacterRecord *, u8);
extern void lc_equipment(u16, CharacterRecord *);
extern void lc_finish_character(int, u8);
extern int lc_special_scenario(void);
extern void lc_clear(void *, int);
extern char *lc_copy_name(char *, const char *);

void lc_scenario_member(int index, const u8 *source, int selector, u8 flag, u8 source_id)
{
    CharacterRecord *record;
    const u8 *spec;
    int offset, member;
    u8 cls, copy;
    record = (flag || source_id >= 30) ? &g_scenario_character_records[index] : &g_player_character_records[index].record;
    offset = selector == 0 ? 0 : selector == 1 ? 7 : 16;
    spec = source + offset;
    if (selector && source[25] == 'L' && source[26] == 'S') {
        member = 1;
        while (member < 5 && g_squad_records[source_id].members[member]) ++member;
        if (member < 5) {
            offset = (source[25 + member * 2] << 8) | source[26 + member * 2];
            spec = source + offset * 35;
        }
    }
    cls = spec[0];
    record->primary_class_id = cls;
    copy = g_class_records[cls].related_class_id;
    record->secondary_class_id = copy ? copy : cls;
    lc_initialize(record, lc_scenario_level + spec[1]);
    record->equipment_slot_0 = 0;
    record->equipment_slot_1 = 0;
    record->equipment_slot_2 = 0;
    record->equipment_slot_3 = 0;
    lc_equipment((spec[2] << 8) | spec[3], record);
    lc_equipment((spec[4] << 8) | spec[5], record);
    record->fatigue = 0;
    record->status_flags = selector == 0 ? 0x82 : 0x80;
    lc_finish_character(flag != 0 || source_id >= 30, index);
    if (lc_special_scenario() && source_id == 30 && selector == 0) {
        lc_clear(record->name, sizeof(record->name));
        lc_copy_name((char *)record->name, lc_special_name);
    }
    if (!flag && source_id < 30) {
        CharacterRecord56 *player = (CharacterRecord56 *)record;
        player->field_34 = index;
        player->experience = player->field_36 = player->field_37 = 0;
    }
}
