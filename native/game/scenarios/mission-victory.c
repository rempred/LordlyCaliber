/* Authored maps without enemy squads win by liberating their declared enemy
 * stronghold. Ordinary missions retain the native boss/army predicate.
 * Site flags and local indexing are from accepted func_00127830 and
 * func_00108AA0_group; no persistent story flags are repurposed. */
#include "mission-victory-config.h"
#include "game/map_unit.h"
#include "game/stage_site.h"

typedef struct ModeFrame {
    const struct ModeFrame *parent;
    u16 mode;
} ModeFrame;

extern volatile u8 lc_mission_key;
extern volatile u32 lc_site_count;
extern volatile s32 lc_mission_result;
extern volatile u16 lc_field_mode;
extern volatile u8 lc_scene_active;
extern volatile u16 lc_mode_delay, lc_next_mode, lc_exit_pending;
extern const ModeFrame *volatile lc_current_frame;
extern int lc_native_mission_victory(void);
extern int lc_native_mission_briefing_site(void);
static const u8 mission_rule[] = LC_OBJECTIVES;
static const u8 briefing_objective[] = LC_BRIEFING_OBJECTIVES;
int lc_authored_mission_victory(void) {
    const unsigned key = lc_mission_key;
    const unsigned objective = key < sizeof(mission_rule) ? mission_rule[key] : 0;
    int result;
    if (objective & 128) {
        lc_mission_key = objective & 127;
        result = lc_native_mission_victory();
        lc_mission_key = key;
        return result;
    }
    if (!objective) return lc_native_mission_victory();
    if (objective > lc_site_count) return 0;
    return (g_stage_site_records[objective - 1].field_06[23] & 6) == 2;
}

int lc_authored_mission_briefing_site(void) {
    const unsigned key = lc_mission_key;
    const unsigned count = lc_site_count;
    const MapUnit *squad = g_map_unit_ptrs[30];
    unsigned objective;
    if (key >= sizeof(mission_rule) || !mission_rule[key]) return lc_native_mission_briefing_site();

    // Retail finds a site under opposing squad 30. An authored mission can
    // have an enemy stronghold without that squad, or move it independently.
    if (squad && (squad->flags & MAP_UNIT_FLAG_WAKEABLE)) {
        const int site = lc_native_mission_briefing_site();
        if ((unsigned)site < count) return site;
    }
    if (!count) return -1;
    objective = briefing_objective[key];
    return objective && objective <= count ? objective - 1 : 0;
}

unsigned lc_authored_mission_exit(void) {
    /* A directly completed mission has no Director scene to forward the VM
     * request. The native field exit otherwise pops the mode stack. Its root
     * can be the battlefield because opening the mission replaced the map. */
    if (lc_mission_result == -2 &&
        (lc_field_mode & 0xff00) == 0x0300 &&
        !lc_scene_active && !lc_mode_delay &&
        lc_next_mode == 0x8005) {
        const ModeFrame *frame = lc_current_frame;
        if (frame && frame->parent && frame->parent->mode == 5) return 0xfffe;
        return 0x8005;
    }
    return lc_exit_pending ? 0 : 0xfffe;
}
