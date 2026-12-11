#include "game/cutscene_scene.h"

s32 D_801BEA0C(s32 fmt, s32 w);
u16 D_801BEB28(u16 c);
u32 D_801BEA70(u32 c);
extern u8 D_8018FC19;
static inline void SepiaImg29(void *pix, s32 fmt, s32 h, s32 w) {
    s32 n;
    s32 i;
    n = D_801BEA0C(fmt, w);
    n *= h;
    if (fmt == 2) {
        u16 *p = pix;
        for (i = 0; i < n; i++, p++) {
            *p = D_801BEB28(*p);
        }
    } else if (fmt == 3) {
        u32 *p = pix;
        for (i = 0; i < n; i++, p++) {
            *p = D_801BEA70(*p);
        }
    }
}
static inline void SepiaBank29(u8 *bank) {
    u8 *e = bank + 8;
    s32 k;
    for (k = 0; k < bank[3]; k++) {
        u8 *hdr = e;
        SepiaImg29(hdr + 0x10, 2, (*(u16 *)((u8 *)(hdr) + (6))), (*(u16 *)((u8 *)(hdr) + (4))));
        e = (*(u8 * *)((u8 *)(hdr) + (0xC)));
    }
}
static inline void SepiaOne29(u8 *img) {
    u8 *hdr = img;
    img += 8;
    SepiaImg29(img, hdr[3], (*(u16 *)((u8 *)(hdr) + (6))), (*(u16 *)((u8 *)(hdr) + (4))));
}
extern u8 *D_801D0770;
extern u8 *volatile D_801D07A0;
void D_801C45E0(void);
void D_801C22D0(s32 a);
void func_0029B5A4(void);
void func_0029AF24(void) {
    s32 k;
    if (D_8018FC19 == 2) {
        if (D_801D0770[0] == 0x36 && D_801D0770[1] == 0x34) {
            SepiaOne29(D_801D0770);
        } else {
            SepiaBank29(D_801D0770);
        }
        if (D_801D07A0 != ((void *)0)) {
            SepiaBank29(D_801D07A0);
        }
    } else {
        for (k = 0; k < 20; k++) {
            if (((u8 *)g_cutscene_scene_manager->field_1C04[k]) != ((void *)0)) {
                if (((u8 *)g_cutscene_scene_manager->field_1C04[k])[0] == 0x36 && ((u8 *)g_cutscene_scene_manager->field_1C04[k])[1] == 0x34) {
                    SepiaOne29((u8 *)g_cutscene_scene_manager->field_1C04[k]);
                }
                if (((u8 *)g_cutscene_scene_manager->field_1C04[k])[0] == 0x37 && ((u8 *)g_cutscene_scene_manager->field_1C04[k])[1] == 0x34) {
                    SepiaOne29((u8 *)g_cutscene_scene_manager->field_1C04[k]);
                } else {
                    SepiaBank29((u8 *)g_cutscene_scene_manager->field_1C04[k]);
                }
            }
        }
    }
    D_801C45E0();
    D_801C22D0(1);
    func_0029B5A4();
}
void func_0029B5A4(void);
