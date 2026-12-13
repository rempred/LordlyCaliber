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

/* Existing linked spellings for the same slot callbacks. */
void resource_80225A1C(int slot);
void resource_802260F0(int slot);
void D_80226190(int slot);
void D_802263C4(int slot);
void D_802267DC(int slot);

#endif
