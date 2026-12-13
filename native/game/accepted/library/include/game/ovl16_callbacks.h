#ifndef OB64_OVL16_CALLBACKS_H
#define OB64_OVL16_CALLBACKS_H

struct Obj27;
struct Task27;

int shop_recovery_calculate_fee(short slot);
int shop_recovery_get_treatment_kind(short slot);
void shop_recovery_apply_treatment(short slot);
int shop_recovery_update_scene(void);
int shop_recovery_init_member_list(void *record);
void shop_recovery_draw_yes_no(struct Obj27 *object);
void shop_recovery_draw_goth_balance(struct Obj27 *object);
void shop_recovery_draw_fee_list(struct Obj27 *object);
void shop_recovery_draw_name_list(struct Obj27 *object);
void shop_recovery_draw_member_status_list(struct Obj27 *object);
void shop_recovery_draw_list_cursor(struct Obj27 *object);
int shop_recovery_run_scroll_task(unsigned short message, struct Task27 *task);

void func_00280700(void);

void shop_recovery_build_scene_roster(void);

#endif
