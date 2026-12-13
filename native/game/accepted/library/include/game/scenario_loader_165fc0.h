#ifndef OB64_GAME_SCENARIO_LOADER_165FC0_H
#define OB64_GAME_SCENARIO_LOADER_165FC0_H

struct Panel;
struct Node165;

void func_00165FC0(void);
void func_00167AC0(struct Panel *panel, signed char *text, int key);
void func_00167DE0(unsigned char index);
void func_0016A56C(float x0, float z0, float y0, float x1, float z1, float y1, unsigned char index);
void func_0016BA08(int slot);
void func_0016BB6C(int slot);
void func_0016BC80(void);
void func_0016C3F0(void);
void func_0016C98C(struct Panel *panel, int index);
void func_0016D22C(struct Panel *panel, unsigned char mode);
void func_0016D600(void *value, unsigned char selection);
void func_0016D6A4(int slot);
unsigned char func_0016DB68(unsigned short *buttons);
void func_0016DCE4(void);
void func_0016E548(float matrix[4][4], float x, float z, float angle);
void func_0016E790(int *state);
void func_0016E868(void);
void func_0016F990(void);
void func_0016ECA0(void);
void stage_map_draw_two_choice_panel(struct Panel *panel, int index);
void func_0016C8B8(int slot);
void func_0016D7E8(int slot);
void func_0016DACC(int slot);
void func_0016B430(int slot);
void func_0016B720(int slot);
void func_001677A8(struct Panel *panel, int index);
void func_00167B80(unsigned short id, struct Node165 *node);

#endif
