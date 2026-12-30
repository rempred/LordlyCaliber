#include "enemy-capacity.h"
#include "capacity-save.h"
#include "game/character_record.h"
#include "native-services.h"

/* Existing packed codec and name-conversion services, bound by the linker.
 * The descriptor retains every retail field and grows only the enemy/source
 * counts. Permanent scratch avoids hundreds of tiny allocations during saving.
 */
extern unsigned char lc_capacity_name_work[LC_ENEMY_HANDLES][16];
extern unsigned char lc_capacity_quick_descriptor[];
extern void lc_capacity_clear(void *, int);
void lc_capacity_pack(unsigned char *data, const void *descriptor);
void lc_capacity_unpack(const unsigned char *data, const void *descriptor);

void lc_capacity_quick_save(unsigned char *data)
{
    unsigned int i, j;
    void (*name_encode)(const unsigned char *, unsigned char *) =
        (void (*)(const unsigned char *, unsigned char *))lc_native_services[LC_NSVC_NAME_ENCODE];
    for (i = 0; i < LC_ENEMY_HANDLES; ++i) {
        for (j = 0; j < 16; ++j) lc_capacity_name_work[i][j] = g_scenario_character_records[i].name[j];
        name_encode(lc_capacity_name_work[i], g_scenario_character_records[i].name);
    }
    lc_capacity_pack(data, lc_capacity_quick_descriptor);
    for (i = 0; i < LC_ENEMY_HANDLES; ++i)
        for (j = 0; j < 16; ++j) g_scenario_character_records[i].name[j] = lc_capacity_name_work[i][j];
    lc_capacity_tags_save(data + LC_CAPACITY_QUICK_BYTES);
}
void lc_capacity_quick_load(const unsigned char *data)
{
    unsigned int i, j;
    unsigned char name[16];
    void (*name_decode)(const unsigned char *, unsigned char *) =
        (void (*)(const unsigned char *, unsigned char *))lc_native_services[LC_NSVC_NAME_DECODE];
    for (i = 0; i < LC_ENEMY_HANDLES; ++i)
        lc_capacity_clear(&g_scenario_character_records[i], sizeof(CharacterRecord));
    lc_capacity_unpack(data, lc_capacity_quick_descriptor);
    for (i = 0; i < LC_ENEMY_HANDLES; ++i) {
        for (j = 0; j < 16; ++j) name[j] = g_scenario_character_records[i].name[j];
        name_decode(name, g_scenario_character_records[i].name);
    }
    lc_capacity_tags_load(data + LC_CAPACITY_QUICK_BYTES);
}
