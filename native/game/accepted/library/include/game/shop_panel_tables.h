#ifndef OB64_GAME_SHOP_PANEL_TABLES_H
#define OB64_GAME_SHOP_PANEL_TABLES_H

#include "common/types.h"

typedef s8 (*ShopStatBonus)(u16 equipment);
typedef s8 (*ShopResistanceBonus)(s32 equipment);

extern u8 *D_80219C5C[50];
extern u8 D_80219D24, D_80219D25, D_80219D26;
extern ShopStatBonus D_80219D28[6];
extern ShopResistanceBonus D_80219D40[7];

#endif
