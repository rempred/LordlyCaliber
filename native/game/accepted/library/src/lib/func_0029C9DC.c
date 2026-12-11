#include "game/cutscene_scene.h"

void bzero(void *p, s32 n);
extern s16 D_8022A994;
extern u8 D_8018FC19;
extern u8 D_8022A997;
void D_80227FD8(s32 a, s32 b);
void D_8023998C(void);
void D_8023A98C(void);
void D_80227010(void);
void *func_000016C4(void *p);
extern s16 *D_8022A97C;
void *func_00001330(u32 size);
u32 D_8009DAF4(u32 id);
void *D_8009DBB8(void *dst, u32 id);
u32 func_0000ABE0(const u8 *p);
u32 func_0000A510(u8 *dst, const u8 *src);
void func_002A21E0(void);
void func_0029C9DC(void) {
    void *raw;
    g_cutscene_scene_manager = func_00001330(0x1CB8);
    bzero(g_cutscene_scene_manager, 0x1CB8);
    D_80227FD8(D_8022A994, 0);
    if (D_8018FC19 == 2) {
        D_8023998C();
    } else if (D_8018FC19 == 0) {
        D_8022A997 = 0;
        D_8023A98C();
    }
    if (D_8022A97C != ((void *)0)) {
        func_000016C4(D_8022A97C);
    }
    raw = func_00001330(D_8009DAF4(0x109EEB0));
    D_8009DBB8(raw, 0x109EEB0);
    D_8022A97C = func_00001330(func_0000ABE0(raw));
    func_0000A510((u8 *)D_8022A97C, raw);
    func_000016C4(raw);
    func_002A21E0();
    D_80227010();
}
