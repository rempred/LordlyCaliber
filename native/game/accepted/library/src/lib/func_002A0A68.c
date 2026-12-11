#include "game/loader_scene.h"
#include "common/types.h"
typedef double f64;
typedef struct BodyActor BodyActor;
extern const double D_80239308, D_80239310;

s16 func_002A0A68(BodyActor *actor, float current_x, float current_z, float target_x, float target_z)
{
    s16 reached;
    f64 current_double;
    f64 target_double;
    f64 tolerance;

    reached = 0;
    current_double = (f64)current_x;
    target_double = (f64)target_x;
    tolerance = D_80239308;
    if (current_double < target_double + tolerance &&
        target_double - tolerance < current_double) {
        /* KMC barrier: preserves coordinate store scheduling ahead of tolerance reload. */
        do {
            actor->x = target_x;
        } while (0);
        reached = 1;
        tolerance = D_80239310;
    }
    target_double = (f64)target_z;
    current_double = (f64)current_z;
    if (current_double < target_double + tolerance &&
        target_double - tolerance < current_double) {
        actor->z = target_z;
        reached += 2;
    }
    return reached;
}
