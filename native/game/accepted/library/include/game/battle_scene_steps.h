#ifndef OB64_GAME_BATTLE_SCENE_STEPS_H
#define OB64_GAME_BATTLE_SCENE_STEPS_H

void func_001F0F90(void *record);
void func_001F1E18(void);

int battle_find_post_battle_class_change(unsigned char *actor);
void func_0021765C(void);
void func_00217FB0(void);
void func_002187BC(void);
void battle_update_class_change_sequence(void);
void func_0021A5C8(void);
void battle_update_regeneration_sequence(void);
void func_0021AE6C(float step, unsigned int extra);

#endif
