#ifndef LC_CAPACITY_MEMBER_H
#define LC_CAPACITY_MEMBER_H
#include "enemy-capacity.h"

extern unsigned short lc_enemy_soldier_max_hp;
extern unsigned char lc_capacity_availability[];
extern void lc_capacity_release_detached(unsigned int source, unsigned int member);
extern void lc_capacity_delete_enemy(unsigned int member);
extern unsigned int lc_capacity_find_enemy(unsigned int class_id);
extern int lc_capacity_transfer_slots(unsigned int source, unsigned short *slots);
extern void lc_capacity_neutral_cleanup(void);
extern int lc_capacity_persuasion(void);
extern void *lc_capacity_talk_target(void);
extern unsigned char lc_battle_results[4];
extern int lc_capacity_player_count(void);

/* The preview services take a pool flag instead of a squad index. */
static inline int pool_soldier(int scenario, unsigned int member)
{
    return scenario ? lc_enemy_is_soldier(member) : member >= 100;
}
#endif
