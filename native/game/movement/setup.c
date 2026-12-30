/* Scenario setup owns rewards, artwork and other features too. Replace only
 * its movement table copy/storm block (US Rev 0 z64 102DB0..102E34).
 * The native copy service takes SOURCE first, DESTINATION second. */
#include "movement_config.h"
#include "native-services.h"
typedef struct MovementCosts { unsigned short terrain[32]; } MovementCosts;
extern MovementCosts lc_movement_initial[], lc_movement_working[];
extern void lc_movement_copy(const void *, void *, unsigned int);

void lc_movement_setup(void) {
    int row, blocked = 0;
    unsigned char scenario = *(const volatile unsigned char *)lc_native_services[LC_NSVC_SCENARIO_KEY_PTR];
    int (*flag_fn)(int) = (int (*)(int))lc_native_services[LC_NSVC_MOVEMENT_FLAG];
    lc_movement_copy(lc_movement_initial, lc_movement_working, LC_MOVE_ROWS * sizeof(MovementCosts));
    if (scenario == 13)
        blocked = flag_fn(14);
    else if (scenario == 17)
        blocked = flag_fn(15);
    if (blocked)
        for (row = LC_MOVE_ROWS - 1; row >= 0; --row)
            lc_movement_working[row].terrain[23] = 0xffff;
}
