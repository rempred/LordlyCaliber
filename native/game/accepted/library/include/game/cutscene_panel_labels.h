#ifndef OB64_GAME_CUTSCENE_PANEL_LABELS_H
#define OB64_GAME_CUTSCENE_PANEL_LABELS_H

#include "common/types.h"

extern const char D_8023E040[];
extern const char *const D_8023E060[16];
extern const char D_8023E0A0[];
extern const u8 D_8023E0DC[];
extern const char D_8023E260[15][8];

typedef struct {
    char rebel[8];
    char empty[4];
    char second_prince[16];
    char heir[24];
    char progenitor[20];
    char king[8];
    char pope[8];
    char caliginous_order[20];
    char holy_lodis_empire[24];
    char revolutionary_army[24];
    char eastern_orthodox_church[28];
    char southern_division[24];
    char eastern_division[20];
    char western_division[20];
    char central_division[20];
    char kingdom_of_palatinus[28];
} PanelSubjectLabels;

extern const PanelSubjectLabels D_8023E3A0;

#endif
