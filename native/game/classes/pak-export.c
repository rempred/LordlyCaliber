/* Compiled C replacement for func_00074f90 (Controller Pak export).
 * Adapted from accepted game/accepted/library/src/lib/loader_00071280/campaign_name_date_and_pak_menus.c.
 * Delegates normalized SRAM packaging and Pak checksums to lc_pak_export. */
#include "game/nu_cont_pak_file.h"
void func_0001b240(unsigned char *companyCode, unsigned char *gameCode);
void func_0001afd0(struct NUContPakFile *file, unsigned int contNo);
void *resource_alloc(unsigned int);
void *resource_free(void *ptr);
extern u8 *D_8019780C;
s32 memcmp_0002cc90(void *a, void *b, s32 n);
void func_0001aaa0(void);
void func_0001aac0(void);
typedef struct {
    u32 size;
    u8 pad4[0x1C];
} NoteState712;
typedef struct {
    u8 pad[0x54];
    NoteState712 st[16];
} PakNotes712;
void func_0001b320(struct NUContPakFile *, void *);
void func_0001b290(struct NUContPakFile *, int, int, unsigned char *, unsigned int);
extern u8 D_801A1DB8[];
extern u8 D_801A1DBC[];
extern signed char D_801A2464[];
extern s32 lc_pak_export(u32 slot, u8 *file, u32 size);

static inline s32 PakChanged712(void) {
    u8 states[16][0x20];
    s32 i;
    s32 v;
    s32 err = 0;
    for (i = 0; i < 16; i++) {
        (*(s32 *)((u8 *)(D_8019780C) + (0x258))) = i;
        func_0001b320((struct NUContPakFile *)(D_8019780C + 0x254), states[i]);
        if ((v = (*(s32 *)((u8 *)(D_8019780C) + (0x25C)))) != 0) {
            (*(s32 *)((u8 *)(D_8019780C) + (0x438))) = v;
            err = 1;
            break;
        }
    }
    if (err != 0) {
        return 1;
    }
    for (i = 0; i < 16; i++) {
        if (memcmp_0002cc90(&((PakNotes712 *)D_8019780C)->st[i], states[i], 0x20) != 0) {
            err = 1;
            break;
        }
    }
    return err != 0;
}

s32 func_00074f90(void) {
    s32 r;
    u8 *save;
    s32 v;
    if ((*(s32 *)((u8 *)(D_8019780C + (*(s32 *)((u8 *)(D_8019780C) + (0x50))) * 4) + (0x450))) == -1) {
        s32 code = 0;
        s32 n = 0;
        s32 j;
        for (j = 0; j < 16; j++) {
            n += (*(u16 *)((u8 *)(D_8019780C + j * 32) + (0x5C))) != 0;
        }
        if (n == 16) {
            code = 0x76;
        }
        if (code != 0) {
            (*(s32 *)((u8 *)(D_8019780C) + (0x3C))) = code;
            return 2;
        }
    }
    save = resource_alloc(0x1900);
    if (!lc_pak_export((u32)(*(s32 *)((u8 *)(D_8019780C) + (0x48))), save, 0x1900)) {
        resource_free(save);
        return 0;
    }
    (*(s32 *)((u8 *)(D_8019780C) + (0x438))) = 0;
    func_0001aaa0();
    func_0001afd0((struct NUContPakFile *)(D_8019780C + 0x254), 0);
    r = 0;
    if ((v = (*(s32 *)((u8 *)(D_8019780C) + (0x25C)))) != 0) {
        (*(s32 *)((u8 *)(D_8019780C) + (0x438))) = v;
    }
    switch ((*(u32 *)((u8 *)(D_8019780C) + (0x438)))) {
        case 2:
            if (PakChanged712()) {
                break;
            }
        case 0:
            func_0001b240(D_801A1DB8, D_801A1DBC);
            func_0001b0a0((struct NUContPakFile *)(D_8019780C + 0x254), D_8019780C + 0x43C, (u8 *)D_801A2464, 1, 0x1900);
            if ((v = (*(s32 *)((u8 *)(D_8019780C) + (0x25C)))) != 0) {
                (*(s32 *)((u8 *)(D_8019780C) + (0x438))) = v;
            } else {
                func_0001b290((struct NUContPakFile *)(D_8019780C + 0x254), 0, 0x1900, save, 1);
                if ((v = (*(s32 *)((u8 *)(D_8019780C) + (0x25C)))) != 0) {
                    (*(s32 *)((u8 *)(D_8019780C) + (0x438))) = v;
                }
            }
            break;
        case 10:
            r = 1;
            break;
    }
    func_0001aac0();
    resource_free(save);
    return r;
}
