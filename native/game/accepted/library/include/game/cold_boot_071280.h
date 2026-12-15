#ifndef OB64_GAME_COLD_BOOT_071280_H
#define OB64_GAME_COLD_BOOT_071280_H

struct Panel;

void campaign_init_name_and_date_entry(void);
int campaign_finish_name_and_date_entry(void);
int save_menu_refresh_pak_directory(void);
int save_menu_import_pak_note_to_slot(int note);
void campaign_draw_name_and_pak_background(int source);
void campaign_draw_date_input_panel(struct Panel *panel, int slot);
void campaign_draw_name_and_caret(struct Panel *panel, int slot);
void campaign_draw_converted_date(int x, int y);
void save_menu_draw_pak_heading(struct Panel *panel, int slot);
void save_menu_draw_pak_note_preview(struct Panel *panel, int index);
void save_menu_draw_save_header(unsigned char *record, int x, int y, int slot);

int campaign_update_name_and_date_entry(void);
int save_menu_update_pak_menu(void);
void campaign_draw_name_and_date_entry(int frame_word);
void save_menu_draw_pak_menu(int frame_word);
void campaign_draw_name_and_date_fade(struct Panel *panel, int slot);
void campaign_draw_converted_date_panel(struct Panel *panel, int slot);
void save_menu_draw_pak_fade(struct Panel *panel, int slot);
void save_menu_draw_first_slot_panel(struct Panel *panel, int slot);
void save_menu_draw_second_slot_panel(struct Panel *panel, int slot);
void save_menu_draw_pak_message(struct Panel *panel, int slot);
void save_menu_draw_pak_recovery_choices(struct Panel *panel, int slot);
void campaign_draw_name_keyboard(struct Panel *panel, int slot);
void save_menu_draw_pak_directory(struct Panel *panel, int slot);

#endif
