#include "common/os_thread.h"

static Thread D_800AF440;
static Thread D_800AF5F0;

void (*D_800E7A18)(void);

extern double D_800B17A0;
extern int D_800C6D60;

void func_00028450(void);
void func_0001a340(void);
void func_00019050(unsigned char mode, unsigned char retraces);
void func_00025a10(unsigned int features);
void early_boot_resource_loader(void *argument);
void func_00024d50(Thread *thread, int priority);

void boot_subsystem_init_and_dispatch(void *argument);

void func_0000FC80(void)
{
    func_00028450();
    osCreateThread(&D_800AF440, 1, boot_subsystem_init_and_dispatch, 0, &D_800B17A0, 10);
    osStartThread(&D_800AF440);
}

void boot_subsystem_init_and_dispatch(void *argument)
{
    D_800E7A18 = 0;
    func_0001a340();
    func_00019050(2, 1);
    func_00025a10(0x5A);
    osCreateThread(&D_800AF5F0, 3, early_boot_resource_loader, 0, &D_800C6D60, 10);
    osStartThread(&D_800AF5F0);
    func_00024d50(&D_800AF440, 0);
    while (1) {
        if (D_800E7A18) {
            D_800E7A18();
        }
    }
}
