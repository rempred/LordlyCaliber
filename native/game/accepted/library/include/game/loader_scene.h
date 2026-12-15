#ifndef OB64_GAME_LOADER_SCENE_H
#define OB64_GAME_LOADER_SCENE_H

#include "common/types.h"

struct Panel;
struct PanelContent;
struct PanelSlot;

struct Vec3f;
void func_0029CD64(struct Vec3f *position, float *out, void *transform);
int func_002a4044(void);
void func_0029A59C(int slot, int mode, int height, int duration);
void func_0029BDF8(int slot);
int func_0029C92C(int index);
int func_002a3efc(int index);
void cutscene_actor_set_scale(int slot, int value);
struct BodyActor {
    unsigned char pad000[0xE4];
    int slot;
    unsigned char pad0E8[0x34];
    float x, y, z;
    unsigned char pad128[0x10];
    short animation;
    unsigned char pad13A[0xD];
    unsigned char unitIndex;
    unsigned char pad148;
    unsigned char sourceIndex;
};
short func_002A0A68(struct BodyActor *actor, float x, float z, float target_x, float target_z);
u8 func_0029E7E0(u8 *entry);
void func_002A7C4C(unsigned short message, unsigned char *context);
void func_002A7F3C(unsigned short message, unsigned char *context);
float func_0029D158(unsigned char *actor, float *point);
float func_0029D1B8(unsigned char *actor, float *point);
void func_002A6E50(void);
void func_0029BBD8(unsigned char *actor);
struct SceneTransition {
    unsigned char mode, pad;
    unsigned short elapsed, duration;
    unsigned char *image;
    void *data;
};
void func_002A44EC(unsigned char mode, unsigned short duration);
void func_002AF884(u8 *o);
s16 func_002B0D30(s32 selector, s32 count_override);
void func_0029BEF4(int command, void *indices);
int func_0025FD00(int value);
void func_0029C1B8(int *from, int *to, int duration, int slot);
void func_0029C624(int slot, int first, int last, int direction, int duration);
void func_002a3bc0(int resource, int slot, int path_index, int samples);
void func_002A6150(int slot, int preset);
struct LoaderSpriteEntry;
int func_0029F5E8(struct LoaderSpriteEntry *entry, unsigned char alpha, unsigned char slot);
void func_002A0088(int id, int value, int x, int y, int flag, int slot, unsigned char bits, int value96, int mode, int packed);
void func_0029D2B4(void);
struct PanelChoices { unsigned short ids[14], counts[14]; };
void func_002A4B44(struct PanelChoices *choices);
void inventory_add_equipment(unsigned short id, int amount, int unused);
struct PanelContent *func_002A4F78(struct Panel *, int);
void func_002A51F0(struct Panel *, int);
void func_002A52B0(struct Panel *, int);
void func_002A5CFC(struct Panel *, int);
int func_002A68C0(struct Panel *, struct PanelSlot *);
struct PanelContent *func_002A47C0(struct Panel *, int);
void func_002A54A8(unsigned short *, struct Panel *);
int func_002A6BE4(struct Panel *);

#endif
