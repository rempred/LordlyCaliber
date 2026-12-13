#ifndef GAME_UNIT_CLEANUP_H
#define GAME_UNIT_CLEANUP_H

/* Unit storage is aligned and uses the common cleanup fields through +0xA0. */
void func_001072B8(void *unit);
void func_0010746C(void *unit);
void map_unit_reset_expired_avoidance_path(void *unit);

#endif
