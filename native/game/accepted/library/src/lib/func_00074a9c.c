#include "game/cold_boot_071280.h"
#include "common/types.h"
#include "game/boot_resource_dma.h"
#include "game/nu_cont_pak_file.h"

extern u8 *D_8019780C;
typedef struct {
    s16 words[13];
} NoteHeader;
typedef struct {
    u32 size;
    u8 data[28];
} NoteState;
extern void *resource_alloc(u32);
extern void *resource_free(void *);
extern void *D_80074AD4(s32);
extern s32 memcmp_0002cc90(void *, void *, s32);
extern void func_0001aaa0(void);
extern void func_0001aac0(void);
extern void func_0001afd0(NUContPakFile *, u32);
extern void func_0001b320(NUContPakFile *, void *);
extern void func_0001b240(u8 *, u8 *);
extern void func_0001b290(NUContPakFile *, int, int, u8 *, u32);
extern u8 D_801A1DB8[], D_801A1DBC[];
extern u16 D_80075AC4(u8 *, u16);
extern u16 D_80075B60(u8 *, u16);

#define PAK_FILE ((NUContPakFile *)(D_8019780C + 0x254))
#define PAK_STATUS (*(s32 *)(D_8019780C + 0x438))
#define SAVE_OFFSET(state) (*(s32 *)((state) + 0x48) * 0x1850 + 16)
#define SAVE_SLOT (*(s32 *)(D_8019780C + 0x48))
#define NOTE_SIZE(note) (((u32 *)((u32)D_8019780C + ((u32)(note) << 5)))[0x54 / sizeof(u32)])
#define NOTES ((NoteState *)(D_8019780C + 0x54))

static inline s32 pak_notes_changed(void)
{
    u8 states[16][0x20];
    s32 i;
    s32 status;
    s32 changed = 0;
    for (i = 0; i < 16; i++) {
        PAK_FILE->file_no = i;
        func_0001b320(PAK_FILE, states[i]);
        if ((status = PAK_FILE->error) != 0) {
            PAK_STATUS = status;
            changed = 1;
            break;
        }
    }
    if (changed != 0) {
        return 1;
    }
    for (i = 0; i < 16; i++) {
        if (memcmp_0002cc90(&NOTES[i], states[i], 0x20) != 0) {
            changed = 1;
            break;
        }
    }
    return changed != 0;
}

static inline void refresh_headers(void)
{
    NoteHeader *header = D_80074AD4(0);
    if (header) {
        *(NoteHeader *)(D_8019780C + 0x264) = *header;
    } else {
        D_8019780C[0x264] = 0xFF;
    }
    resource_free(header);
    header = D_80074AD4(1);
    if (header) {
        *(NoteHeader *)(D_8019780C + 0x27E) = *header;
    } else {
        D_8019780C[0x27E] = 0xFF;
    }
    resource_free(header);
}

s32 func_00074a9c(s32 note)
{
    s32 result = 0;
    u8 *save = resource_alloc(NOTE_SIZE(note));
    u8 *payload = save + 0x20;
    NoteHeader *header = (NoteHeader *)save;
    u16 first, second;
    s32 status;

    PAK_STATUS = 0;
    func_0001aaa0();
    func_0001afd0(PAK_FILE, 0);
    if ((status = PAK_FILE->error) != 0) {
        PAK_STATUS = status;
    }
    switch ((u32)PAK_STATUS) {
    case 2:
        if (pak_notes_changed()) {
            break;
        }
        /* Fall through after the note directory has been checked. */
    case 0:
        func_0001b240(D_801A1DB8, D_801A1DBC);
        func_0001b0a0(PAK_FILE, (u8 *)&NOTES[note] + 14, (u8 *)&NOTES[note] + 10, 0,
                      NOTE_SIZE(note));
        if (PAK_FILE->error != 0) {
            PAK_STATUS = PAK_FILE->error;
        } else {
            func_0001b290(PAK_FILE, 0, NOTE_SIZE(note), save, 0);
            if ((status = PAK_FILE->error) != 0) {
                PAK_STATUS = status;
                break;
            }
            first = D_80075AC4(payload + 12, 0x1844);
            second = D_80075B60(payload + 12, 0x1844);
            if (((u16 *)payload)[0] == first && ((u16 *)payload)[1] == second) {
                u8 *state = D_8019780C;
                ((u16 *)payload)[0] += SAVE_OFFSET(state);
                ((u16 *)payload)[1] += SAVE_OFFSET(state);
                func_0001a4f0(SAVE_OFFSET(state), payload, 0x1850, 1);
                *(NoteHeader *)(SAVE_SLOT * 26 + D_8019780C + 0x264) = *header;
            }
        }
        break;
    case 10:
        result = 1;
        break;
    }
    func_0001aac0();
    resource_free(save);
    refresh_headers();
    return result;
}
