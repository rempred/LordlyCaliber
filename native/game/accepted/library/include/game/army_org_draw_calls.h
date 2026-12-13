#ifndef GAME_ARMY_ORG_DRAW_CALLS_H
#define GAME_ARMY_ORG_DRAW_CALLS_H

void army_org_draw_panel_icon(int x, int y, int index);
void army_org_load_4bit_panel_texture(void *palette, void *image, unsigned short width, unsigned short height, unsigned short mode);
void army_org_draw_signed_digits(int x, int y, int number, int digits);
void army_org_draw_magnitude_digits(int x, int y, int number, int digits);
void army_org_draw_alternate_magnitude_digits(int x, int y, int number, int digits);

void army_org_draw_empty_panel_overlay(int x, int y, int alpha, unsigned char mode);

#endif
