#include "game/ovl03_map_draw.h"
#include "common/types.h"
#include "common/bcopy.h"


extern Point gOvl03ClipTransform[4];
extern float D_801AD550, D_801AD554, D_801AD558, D_801AD55C, D_801AD560, D_801AD564, D_801AD568, D_801AD56C, D_801AD570, D_801AD574, D_801AD578, D_801AD57C;

s32 func_000F094C(FrustumF63 *planes, Point points[8], float transform[4][4])
{
    s32 plane, corner;
    float x, y, z, offsetX, offsetY, offsetZ;
    bcopy(transform, gOvl03ClipTransform, sizeof(gOvl03ClipTransform));
    for (corner = 0; corner < 8; corner++) {
        float *point = points[corner];
        x = point[0];
        y = point[1];
        z = point[2];
    }
    offsetX = -planes->eye[0];
    offsetY = -planes->eye[1];
    offsetZ = -planes->eye[2];
    for (plane = 0; plane < 4; plane++) {
        float nx = planes->plane[plane][0], ny = planes->plane[plane][1], nz = planes->plane[plane][2];
        for (corner = 0; corner < 8; corner++) {
            float *point = points[corner];
            x = D_801AD550 * point[0] + D_801AD55C * point[1];
            x += D_801AD568 * point[2];
            x += D_801AD574;
            y = D_801AD554 * point[0] + D_801AD560 * point[1] + D_801AD56C * point[2] + D_801AD578;
            z = D_801AD558 * point[0] + D_801AD564 * point[1] + D_801AD570 * point[2] + D_801AD57C;
            if ((x + offsetX) * nx
                + (y + offsetY) * ny
                + (z + offsetZ) * nz >= 0.0f) {
                break;
            }
        }
        if (corner == 8) return 0;
    }
    return 1;
}
