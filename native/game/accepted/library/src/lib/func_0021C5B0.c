#include "game/battle_panel_draw.h"
#include "game/battle_scene_steps.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct { s32 words[16]; } Matrix;
typedef struct { s16 words[8]; } Vertex;
typedef struct {
    void *unused00[2];
    Matrix *matrices;
    void *unused0C;
    Vertex *vertices;
} FrameBuffers;
typedef struct { u8 *img; } ImgRef1F8;
typedef struct {
    ImgRef1F8 first;
    u8 unknown04[0x2C];
    ImgRef1F8 second;
    u8 unknown34[0x50];
    s16 translate_x, translate_y, scale_x, scale_y;
} DrawState;
typedef struct { s16 scale[4], translate[4]; } Viewport;

extern DrawState D_801D0770;
extern Viewport D_801E5C48, D_801E5C58;
extern u16 gCardMatrixCount, D_800E79E0;
extern Matrix *D_801969B0;
extern Vertex *D_80197178;
extern u8 D_801CEAA8, D_801CEAA9, D_801CEAAA, D_801CEAAB;
extern s16 D_801D0758, D_801D075A, D_801D075C, D_801D075E;
extern u8 *g_battle_scene_context;

int func_001F8DC4(void);
int func_001F8D88(void);
int func_001F8DD0(void);
void func_001FC3BC(u8 *record);
void func_001FEA1C(ImgRef1F8 *image);
void func_001FED0C(ImgRef1F8 *image);
void func_00263050(void);
void func_00262F50(u16 value);
void func_001F8BDC(u8 value);
void func_001F8A54(void);
void func_001F3790(void);
void func_00228090(void);

void func_0021C5B0(s32 frame_address)
{
    FrameBuffers *buffers = (FrameBuffers *)frame_address;

    D_801969B0 = buffers->matrices + gCardMatrixCount;
    D_80197178 = buffers->vertices + D_800E79E0;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    D_801E5C48.translate[0] = D_801D0770.translate_x + 640;
    D_801E5C48.translate[1] = D_801D0770.translate_y + 480;
    D_801E5C48.scale[0] = D_801D0770.scale_x + 640;
    D_801E5C48.scale[1] = D_801D0770.scale_y + 480;
    COMBAT_DRAW_PAIR(0xDC080008, (u32)&D_801E5C48);
    if (func_001F8DC4()) {
        func_001FC3BC((u8 *)&D_801D0770.first);
        func_001FEA1C(&D_801D0770.first);
    }
    func_00263050();
    func_00262F50(1);
    func_001F8BDC(D_801CEAA8);
    func_001F8A54();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001F3790();
    func_001F8BDC(D_801CEAA9);
    if (func_001F8DD0()) {
        func_001FC3BC((u8 *)&D_801D0770.second);
        func_001FED0C(&D_801D0770.second);
    }
    func_00262F50(2);
    func_001F8BDC(D_801CEAAA);
    COMBAT_DRAW_PAIR(0xDC080008, (u32)&D_801E5C58);
    if (func_001F8D88()) {
        func_002006E8(D_801D075C, D_801D075E, D_801D0758, D_801D075A);
        func_00228090();
    }
    func_001F8BDC(D_801CEAAB);
    switch (g_battle_scene_context[0x6044]) {
    case 1: func_0021765C(); break;
    case 2: func_00217FB0(); break;
    case 3: func_002187BC(); break;
    }
    gCardMatrixCount += D_801969B0 - (buffers->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (buffers->vertices + D_800E79E0);
}
