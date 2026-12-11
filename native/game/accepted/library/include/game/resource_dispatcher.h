#ifndef OB64_GAME_RESOURCE_DISPATCHER_H
#define OB64_GAME_RESOURCE_DISPATCHER_H

void cutscene_camera_emit_view(void);
void cutscene_actor_build_matrices(float rotation[4][4], float scale[4][4], unsigned char *record);
void func_002AA1EC(void *record);
void func_002AA62C(void);
short func_002AB2A8(short duration);
void func_002AC14C(void);
int func_002AD7B0(void);
void func_002ADA48(void);
void func_002ADA80(void);
void func_002ADAB4(void);
void func_002ADAF4(void);
void func_002ADF30(void);

void func_002AFA68(void);
void func_002AFC68(unsigned char layer, int count);
void func_002B04FC(int layer, int count);
void func_002B3FE4(void);
void cutscene_edges_init(int kind);
void cutscene_edges_update(void);
void func_002B17FC(unsigned short *a, unsigned short *b, unsigned short *c, float *plane);
void func_002AF470(short x1, short y1, short x2, short y2, int mode0, int mode1);
void func_002AF6C0(void *source);
void func_002B0E8C(int slot, int index, int group);
int func_002B1028(int resource, int sequence, int duration);
int func_002B57C4(int slot);
int func_002B6EDC(int slot);

#endif
