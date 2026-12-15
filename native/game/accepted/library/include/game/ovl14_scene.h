#ifndef OB64_GAME_OVL14_SCENE_H
#define OB64_GAME_OVL14_SCENE_H

void cutscene_actor_scene_slot_init(int slot);
void cutscene_actor_scene_slot_update(int slot);
void cutscene_actor_scene_slot_draw(int slot);
void cutscene_actor_scene_slot_exit(int slot);
void cutscene_battle_scene_slot_init(int slot);
void cutscene_battle_scene_slot_update(int slot);
void cutscene_battle_scene_slot_draw(int slot);
void cutscene_battle_scene_slot_exit(int slot);
void cutscene_battle_variant_slot_exit(int slot);
void cutscene_fade_slot_exit(int slot);
void cutscene_resume_battle_if_state_d7(void);
int func_00282F58(void);
void func_0029DA44(int unused);
void battle_scene_reset_actor_actions(int unused);

#endif
