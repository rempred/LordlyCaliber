#include "game/nu_cont_pak_file.h"
#include "game/cold_boot_071280.h"
#include "common/types.h"

extern u8 *D_8019780C;
extern void bzero(void *, unsigned int);
extern void func_0001aaa0(void);
extern void func_0001aac0(void);
extern void func_0001afd0(struct NUContPakFile *, u32);
extern s32 func_0001b030(struct NUContPakFile *);
extern void func_00074748(void);

#define STATE_WORD(offset) (*(s32 *)(D_8019780C + (offset)))
#define PAK_FILE ((NUContPakFile *)(D_8019780C + 0x254))

s32 func_00074974(void)
{
    s32 status, mode;

    bzero(D_8019780C + 0x54, 0x200);
    bzero(D_8019780C + 0x254, 0x10);
    STATE_WORD(0x438) = 0;
    func_0001aaa0();
    func_0001afd0(PAK_FILE, 0);
    mode = PAK_FILE->type;
    if (mode == 1) {
        status = PAK_FILE->error;
        if (status != 0) {
            if (status != 2 || STATE_WORD(0x474) != 0) {
                STATE_WORD(0x438) = status;
                goto done;
            }
            STATE_WORD(0x474) = 1;
        }
        func_00074748();
        STATE_WORD(0x478) = func_0001b030(PAK_FILE);
        if (PAK_FILE->error != 0) {
            if (PAK_FILE->error < 0) {
                goto done;
            }
            if (PAK_FILE->error < 6) {
                STATE_WORD(0x438) = PAK_FILE->error;
            }
        }
    } else {
        status = PAK_FILE->error;
        if (((u32)status - 10) < 2) {
            STATE_WORD(0x438) = 10;
        } else if (mode == 0) {
            STATE_WORD(0x438) = 1;
        } else {
            STATE_WORD(0x438) = status;
        }
    }
done:
    func_0001aac0();
    return STATE_WORD(0x438) == 10;
}
