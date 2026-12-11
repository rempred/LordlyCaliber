#include "game/descriptor_15_image_scene.h"
#include "game/boot_mode_message_fields.h"

void func_001CF960(void);
void func_0004ef60(void);
void func_00051cc0(void);
void bzero(void *buffer, s32 bytes);
void func_001DD5F0(void);
void func_001DDAB4(void);
void func_001DF5F4(void);
void func_001DCE74(void);
void boot_resource_probe_dispatch_apply(s32 key);
extern s32 D_801BA6F0, D_801BA6EC, D_801B8BEC;
extern u8 D_801BA6E1;

void func_001DF788(void)
{
    s32 index;

    func_001CF960();
    func_0004ef60();
    func_00051cc0();
    D_801B8BDC = resource_alloc(sizeof(*D_801B8BDC));
    bzero(D_801B8BDC, sizeof(*D_801B8BDC));
    for (index = 0; index < 6; index++) {
        SizeCE *image = func_001CED40(0x39A1B0, index);
        if (image != 0) {
            D_801B8BDC->images[index] = image;
        }
    }
    func_001DD5F0();
    func_001DDAB4();
    func_001DF5F4();
    func_001DCE74();
    D_801BA6F0 = 0;
    D_801BA6EC = 0;
    D_801BA6E1 = 0;
    D_801B8BEC = 0;
    boot_resource_probe_dispatch_apply(14);
    func_00003564(0, 2, 1, 0x200, 1, 0x80, 0x3700);
}
