#include "game/scenario_loader_171ea0.h"
#include "game/stage_map_site.h"

extern unsigned char D_8018F481;
extern float *D_801F0D28;
int func_0005c110(int flag);
int func_00130C2C(void);

#define COPY_COORDINATE(index) do { position[index] = current[2 + (index)]; } while (0)

void func_00175B9C(float *position) {
    const float *current;
    switch (D_8018F481) {
    case 2:
        func_0012EA80(-1, position);
        if (!func_0005c110(0)) break;
        /* Fall through to use the current position. */
    case 0x27:
    case 0x2f:
    case 0x30:
    case 0x33:
    case 0x3c:
    case 0x3d:
        current = D_801F0D28;
        COPY_COORDINATE(0);
        COPY_COORDINATE(1);
        COPY_COORDINATE(2);
        break;
    case 0x2d:
    case 0x2e:
        func_0012EA80(7, position);
        break;
    default:
        func_0012EA80(func_00130C2C(), position);
        break;
    }
}
