#include "common/bcopy.h"
#include "game/effect_math_e04.h"

extern void *battle_roster_lookup_actor(unsigned int);

void func_0026C994(unsigned int actor_index, void *destination)
{
    void **primary_children = battle_roster_lookup_actor(actor_index);

    func_00023460((unsigned char *)primary_children[0] + 0x44, destination, 0x50);
}
