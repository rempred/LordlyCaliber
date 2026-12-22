#include "game/character_record.h"
#include "game/class_entry.h"
#include "game/battle_clash.h"
#include "game/battle_roster_record.h"
#include "game/battle_record_flag.h"

typedef struct {
    char signature[8];
    u32 bytes, groups;
    u8 reserved[48];
    u8 membership[256];
    s8 bonuses[1];
} AffinityData;

typedef struct {
    char signature[8];
    u32 rom;
    const AffinityData *data;
} AffinityDirectory;

extern const AffinityDirectory lc_affinity_directory;
BattleRosterRecord *battle_side_zero_leader(void);
BattleRosterRecord *battle_side_one_leader(void);

static int class_bonus(const AffinityData *rules, u32 leader, u32 member);

s32 battle_compute_leader_class_bonus(BattleRosterRecord *member)
{
    BattleRosterRecord *leader = battle_actor_is_side_zero(member)
        ? battle_side_zero_leader() : battle_side_one_leader();
#ifdef LC_FIX_PETRIFIED_LEADER
    if (battle_actor_is_absent_or_has_flag_0(leader) || battle_actor_has_flag_1(leader))
#else
    if (battle_actor_is_absent_or_has_flag_0(leader) || battle_actor_has_flag_1(member))
#endif
        return 0;
    return class_bonus(lc_affinity_directory.data, leader->secondary_class_id.word,
                       member->secondary_class_id.word);
}

static int class_bonus(const AffinityData *rules, u32 leader, u32 member)
{
    u32 group;
    if (leader == CLASS_ID_NONE || leader >= 256 || member >= 256)
        return 0;
    group = rules->membership[member];
    if (group >= rules->groups)
        return 0;
    return rules->bonuses[leader * rules->groups + group];
}
