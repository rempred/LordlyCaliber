#ifndef OB64_GAME_TUTORIAL_OVERLAYS_H
#define OB64_GAME_TUTORIAL_OVERLAYS_H

#include "overlays/descriptor_18_table_commands.h"

typedef struct TutorialPanelText {
    const char gatherInfo[44];
    const char displayReport[80];
    const char buyItems[48];
    const char reassignCharacter[72];
    const char transferItem[68];
    const char endStronghold[68];
    const char reportHelp[116];
    const char shopHelp[128];
    const char reassignHelp[156];
    const char transferHelp[124];
    const char endUseItem[64];
} TutorialPanelText;

extern TutorialPanelText g_tutorial_panel_text;
extern TableScriptHandler D_8022D010[], D_8022A9E0[];
extern void (*D_8022D164[])(void);
void func_001C3300(void);
void func_001C332C(void);
void func_001C3534(void);
void func_001C9050(void);
void func_001C906C(void);

#endif
