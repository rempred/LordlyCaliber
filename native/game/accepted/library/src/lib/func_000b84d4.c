#include "game/army_org.h"
#include "common/bcopy.h"

void func_000b84d4(u16 i) {
    bcopy(&ARMY_ORG_WORKSPACE->squads[31], &ARMY_ORG_WORKSPACE->squads[i], sizeof(ArmyOrgSquad));
}
