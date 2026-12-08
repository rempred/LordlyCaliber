#include "game/army_org.h"
#include "common/bcopy.h"

void func_000b848c(u16 i) {
    bcopy(&ARMY_ORG_WORKSPACE->squads[i], &ARMY_ORG_WORKSPACE->squads[31], sizeof(ArmyOrgSquad));
}
