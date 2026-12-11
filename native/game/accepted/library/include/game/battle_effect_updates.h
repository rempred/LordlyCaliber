#ifndef OB64_GAME_BATTLE_EFFECT_UPDATES_H
#define OB64_GAME_BATTLE_EFFECT_UPDATES_H

typedef void (*BattleEffectUpdate)(unsigned short command, void *effect, void *animation);
extern BattleEffectUpdate g_battle_effect_update_table[];
void battle_effect_spawn(void *record, int kind, int value);
void battle_effect_update_all(void);
void func_00226D18(unsigned char *rectangles, int x, int y);

void func_00224F30(unsigned short command, void *effect, void *animation);
void func_00225214(unsigned short command, void *effect, void *animation);
void func_002282A4(unsigned short command, void *effect, void *animation);
void func_002254F8(unsigned short command, void *effect, void *animation);
void func_002285B8(unsigned short command, void *effect, void *animation);
void func_002286EC(unsigned short command, void *effect, void *animation);
void func_002287D8(unsigned short command, void *effect, void *animation);
void func_002258CC(unsigned short command, void *effect, void *animation);
void func_00225A20(unsigned short command, void *effect, void *animation);
void func_002256CC(unsigned short command, void *effect, void *animation);
void func_00225B70(unsigned short command, void *effect, void *animation);
void func_002283A8(unsigned short command, void *effect, void *animation);
void func_0022891C(unsigned short command, void *effect, void *animation);
void func_00225CC0(unsigned short command, void *effect, void *animation);
void func_00225E90(unsigned short command, void *effect, void *animation);
void func_00226060(unsigned short command, void *effect, void *animation);
void func_002284B0(unsigned short command, void *effect, void *animation);

#endif
