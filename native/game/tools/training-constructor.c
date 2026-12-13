#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/boot_archive_record.h"
#include "game/boot_memory_copy.h"
#include "game/character_record.h"
#include "game/character_template.h"

#ifdef LC_ENEMY_CAPACITY
#include "enemy-capacity.h"
extern u16 lc_enemy_soldier_max_hp;
#define ENEMIES ((CharacterRecord *)lc_enemy_characters)
#define SQUADS ((SquadRecord *)lc_capacity_sources)
#else
#define ENEMIES g_scenario_character_records
#define SQUADS g_squad_records
#endif

extern ResourceArchiveTemplate g_training_archive;
extern u16 g_training_override;
extern u8 g_training_mode;
extern struct { u8 high, low, selector; } g_training_selection;
void *resource_dma_read(void *, u32);
u32 resource_read_header_size(u32);
void resource_free(void *);
void clear_bytes(void *, int);
void prepare_battle(void);
int set_mode(int);
void release_battle(void);

/* Independent squads carry one packed template per occupied position. The
 * first still supplies the layout, with up to three followers per group. */
typedef struct {
    u8 class_id;
    s8 level_delta;
    u8 first_high, first_low, second_high, second_low;
} TrainingMember;

typedef union {
    CharacterTemplate template;
    struct {
        TrainingMember leader;
        u8 position;
        TrainingMember second;
        u8 second_positions[3];
        TrainingMember third;
        u8 third_positions[3];
        u8 signature[2], links[8];
    } lineup;
} TrainingRow;
typedef char TrainingRow_size[sizeof(TrainingRow) == sizeof(CharacterTemplate) ? 1 : -1];

static int load_opponents(TrainingRow *rows);
static int strongest_level(const SquadRecord *unit);
static int create_member(const TrainingMember *member, int level);

void training_constructor(void)
{
    TrainingRow rows[SQUAD_MEMBER_SLOT_COUNT];
    SquadRecord *out = &SQUADS[SQUAD_RECORD_COUNT];
    int group, slot, count = 0, independent, level;
    u8 selector = g_training_selection.selector;
    if (g_battle_side1_source.squad_index == SQUAD_RECORD_COUNT)
        return;
    independent = load_opponents(rows);
    if (independent < 0)
        return;
    g_battle_side1_source.squad_index = SQUAD_RECORD_COUNT;
    level = strongest_level(&SQUADS[g_battle_side0_source.squad_index]);
#ifdef LC_ENEMY_CAPACITY
    lc_enemy_reset();
#else
    clear_bytes(ENEMIES, 99 * sizeof(CharacterRecord));
#endif
    clear_bytes(&g_scenario_soldier_pool, sizeof(BattleSoldierPool));
    g_scenario_soldier_pool.total_count = g_scenario_soldier_pool.reserve_count = 120;
    character_build_from_class(&ENEMIES[0], 1, level, 0, 0);
#ifdef LC_ENEMY_CAPACITY
    lc_enemy_soldier_max_hp = ENEMIES[0].max_hp;
#else
    g_scenario_soldier_pool.max_hp = ENEMIES[0].max_hp;
#endif
    clear_bytes(out, sizeof(*out));
    for (group = 0; group < 3; ++group) {
        const TrainingMember *member = group == 0 ? &rows->lineup.leader :
                                       group == 1 ? &rows->lineup.second : &rows->lineup.third;
        const u8 *positions = group == 0 ? &rows->lineup.position :
                              group == 1 ? rows->lineup.second_positions : rows->lineup.third_positions;
        if (group && !member->class_id)
            continue;
        for (slot = 0; slot < (group ? 3 : 1); ++slot) {
            int id;
            if (group && !positions[slot])
                continue;
            if (count >= SQUAD_MEMBER_SLOT_COUNT)
                return;
            id = create_member(independent ? &rows[count].lineup.leader : member, level);
            if (!id)
                return;
            out->members[count] = id;
            out->positions[count] = positions[slot] - 1;
            if (!count) {
                /* Retail Soldiers have a pool slot, never a character row.
                 * Expanded armies allocate a tagged row for either kind. */
#ifndef LC_ENEMY_CAPACITY
                if (id < PLAYER_CHARACTER_TABLE_COUNT)
#endif
                    ENEMIES[id].status_flags = CHARACTER_STATUS_SQUAD_LEADER;
                out->flags = 0x81;
                out->field_0C = selector;
            }
            ++count;
        }
    }
    if (g_battle_clash_descriptor.flags & 8) {
        g_training_mode = 0x44;
        prepare_battle();
        set_mode(8);
        release_battle();
    }
}

static int strongest_level(const SquadRecord *unit)
{
    int slot, maximum = 0;
    for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; ++slot) {
        u8 id = unit->members[slot];
        if (id && id < PLAYER_CHARACTER_TABLE_COUNT) {
            int level = g_player_character_records[id].record.level;
            if (level > maximum)
                maximum = level;
        }
    }
    return maximum < 99 ? maximum : 99;
}

static int load_opponents(TrainingRow *rows)
{
    ResourceArchiveInput input = g_training_archive.input;
    ResourceArchiveRequest request = g_training_archive.request;
    int id = g_training_override ? g_training_override & 32767 :
             (g_training_selection.high << 8) | g_training_selection.low;
    u32 *link = resource_dma_read(0, 0x021ae74c);
    u32 key = *link;
    const TrainingRow *source;
    int independent, slot, count = 1;
    resource_free(link);
    input.size = resource_read_header_size(key);
    input.buffer = resource_dma_read(0, key);
    request.record_index = 0;
    boot_resource_archive_load_many(&input, &request, 1);
    resource_free(input.buffer);
    source = &((const TrainingRow *)request.buffer)[id];
    memcpy_aligned(rows, source, sizeof(*rows));
    independent = rows->lineup.signature[0] == 'L' && rows->lineup.signature[1] == 'S';
    if (independent) {
        for (slot = 0; slot < 3; ++slot) {
            count += rows->lineup.second_positions[slot] != 0;
            count += rows->lineup.third_positions[slot] != 0;
        }
        if (count < 2 || count > SQUAD_MEMBER_SLOT_COUNT)
            independent = -1;
        else
            memcpy_aligned(rows + 1, source + 1, (count - 1) * sizeof(*rows));
    }
    resource_free(request.buffer);
    return independent;
}

static int create_member(const TrainingMember *member, int level)
{
    int id;
#ifdef LC_ENEMY_CAPACITY
    id = lc_enemy_allocate(member->class_id == 1 ? LC_MEMBER_SOLDIER : LC_MEMBER_ORDINARY);
    if (!id)
        return 0;
    if (member->class_id == 1) {
        lc_enemy_soldier_hp[id] = lc_enemy_soldier_max_hp;
        lc_enemy_soldier_state[id] = 1;
        return id;
    }
#else
    if (member->class_id == 1) {
        BattleSoldierPool *pool = &g_scenario_soldier_pool;
        for (id = 0; id < 120 && (pool->status_flags[id] & 1); ++id) {}
        if (id == 120)
            return 0;
        pool->hp[id] = pool->max_hp;
        pool->status_flags[id] = 1;
        return id + PLAYER_CHARACTER_TABLE_COUNT;
    }
    for (id = 1; id < 99 && ENEMIES[id].primary_class_id; ++id) {}
    if (id == 99)
        return 0;
#endif
    character_build_from_class(&ENEMIES[id], member->class_id, level + member->level_delta,
                               (member->first_high << 8) | member->first_low,
                               (member->second_high << 8) | member->second_low);
    return id;
}
