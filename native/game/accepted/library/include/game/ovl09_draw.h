#ifndef OB64_GAME_OVL09_DRAW_H
#define OB64_GAME_OVL09_DRAW_H

struct Panel;
void func_0015E754(struct Panel *panel, int slot);

unsigned char func_0014EBE0(int show, int unit);
unsigned char func_801FDA70(int show, int unit);
void func_0014F3FC(struct Panel *panel, int slot);
void func_00150550(struct Panel *panel, int slot);
void func_0015105C(struct Panel *panel, int slot);
void func_00151634(int x, int y, unsigned int value, int digits);
void func_802004C4(int x, int y, unsigned int value, int digits);
void func_0015F260(int x, int y, unsigned int value, int digits);
void func_8020E0F0(int x, int y, unsigned int value, int digits);
void func_00151BA8(int x, int y);
unsigned short func_00152638(unsigned char member);
void func_0015DF70(void);
void func_8020CE00(void);
void func_001546C8(int left, int top, int right, int bottom);
int func_0015F838(void *markers);
int func_8020E6C8(void *markers);
void func_0015F504(int top, unsigned char first, unsigned char style);

#endif
