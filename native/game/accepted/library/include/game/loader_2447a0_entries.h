#ifndef OB64_GAME_LOADER_2447A0_ENTRIES_H
#define OB64_GAME_LOADER_2447A0_ENTRIES_H

#include "game/character_record.h"

struct Panel;

void func_00244BB0(short sourceIndex, short targetIndex);
void func_00244CE8(short sourceIndex, short targetIndex, short count);
int func_00245208(void);
void func_0024576C(void);
void func_002459B0(void);
void func_00246270(unsigned char *image, int s, int t, int width, int height, float x, float y);
void func_0024660C(unsigned char *image, unsigned char *palette, int s, int t, int width, int height, float x, float y);
void func_00247320(void);
int func_002478D4(void);
void func_00248088(void);
double func_00248A3C(double scale);
void func_00248C20(CharacterRecord56 *character);
void func_0024A1E0(void);
void func_0024A7D8(struct Panel *panel, int index);
int func_0024AF04(void);

#endif
