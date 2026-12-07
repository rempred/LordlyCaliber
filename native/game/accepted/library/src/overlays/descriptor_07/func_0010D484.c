#include "game/stage_map_camera.h"
#include "game/camera_f63_view.h"
extern float hypotf(float, float);
extern float __builtin_sqrtf(float);
extern float D_801F0DC8[];
extern float D_801F3664[3];
extern float D_801F0AD0, D_801F0AD4, D_801F0AD8;
extern float D_801F0AE8, D_801F0AEC, D_801F0AF0;
extern float D_801F0ADC, D_801F0AE0, D_801F0AE4;
extern float D_801F0D8C, D_801F3604, D_801F0B80;
extern float D_801F0D98, D_801F0DA0;
extern int D_801F3610, D_801F0CA4, D_801F0DE0;
extern unsigned char D_801F365D;

#define SQUARE(d) ((d) * (d))
/* The comparison and selected square-root expression are both evaluated in retail. */
#define MAGNITUDE(d) ((d) > 0.0f ? (d) : -(d))
#define FLOOR_STEP(step) do { \
    if ((step) != 0.0f && MAGNITUDE(step) < 0.02197265625f) \
        (step) = (step) > 0.0f ? 0.02f : -0.02f; \
} while (0)

void func_0010D484(float x, float y, float z, void *view, int mode)
{
    float point[3];
    float origin_x, origin_y, origin_z;
    float horizontal, saved_distance, view_distance;
    point[0] = x;
    point[1] = y;
    point[2] = z;
    D_801F3664[0] = D_801F0DC8[0];
    D_801F3664[1] = D_801F0DC8[1];
    D_801F3664[2] = D_801F0DC8[2];
    origin_x = ((CamF63 *)view)->at[0];
    origin_y = ((CamF63 *)view)->at[1];
    origin_z = ((CamF63 *)view)->at[2];
    D_801F3610 = 1;
    D_801F0AD0 = x;
    D_801F0AD4 = y;
    D_801F0AD8 = z;
    D_801F0AE8 = point[0];
    D_801F0AEC = point[1];
    D_801F0AF0 = point[2];
    D_801F0CA4 = mode;

    saved_distance = hypotf(point[0] - D_801F3664[0], point[2] - D_801F3664[2]);
    saved_distance = MAGNITUDE(__builtin_sqrtf(SQUARE(saved_distance) + SQUARE(point[1] - D_801F3664[1])));
    horizontal = hypotf(x - origin_x, z - origin_z);
    horizontal = MAGNITUDE(__builtin_sqrtf(SQUARE(horizontal) + SQUARE(y - origin_y)));
    view_distance = horizontal;

    if (view_distance != 0.0f) {
        if (view_distance > 11.25f) {
            D_801F0ADC = (x - origin_x) * 0.8f / view_distance;
            D_801F0AE0 = (y - origin_y) * 0.8f / view_distance;
            D_801F0AE4 = (z - origin_z) * 0.8f / view_distance;
            if (saved_distance == 0.0f) {
                D_801F0D8C = D_801F3604 = D_801F0B80 = 0.0f;
            } else {
                D_801F0D8C = (point[0] - D_801F3664[0]) * 0.8f / view_distance;
                D_801F3604 = (point[1] - D_801F3664[1]) * 0.8f / view_distance;
                D_801F0B80 = (point[2] - D_801F3664[2]) * 0.8f / view_distance;
            }
        } else if (view_distance < (D_801F0DA0 - D_801F0D98) / 1024.0f) {
            D_801F0ADC = D_801F0AE0 = D_801F0AE4 = 0.0f;
            if (saved_distance == 0.0f) {
                D_801F0D8C = D_801F3604 = D_801F0B80 = 0.0f;
            } else {
                D_801F0D8C = (point[0] - D_801F3664[0]) / 3.0f;
                D_801F3604 = (point[1] - D_801F3664[1]) / 3.0f;
                D_801F0B80 = (point[2] - D_801F3664[2]) / 3.0f;
            }
        } else {
            D_801F0ADC = (x - origin_x) / 15.0f;
            D_801F0AE0 = (y - origin_y) / 15.0f;
            D_801F0AE4 = (z - origin_z) / 15.0f;
            if (saved_distance == 0.0f) {
                D_801F0D8C = D_801F3604 = D_801F0B80 = 0.0f;
            } else {
                D_801F0D8C = (point[0] - D_801F3664[0]) / 15.0f;
                D_801F3604 = (point[1] - D_801F3664[1]) / 15.0f;
                D_801F0B80 = (point[2] - D_801F3664[2]) / 15.0f;
            }
        }
    } else {
        D_801F0ADC = D_801F0AE0 = D_801F0AE4 = 0.0f;
        if (saved_distance == 0.0f) {
            D_801F0D8C = D_801F3604 = D_801F0B80 = 0.0f;
        } else {
            D_801F0D8C = (point[0] - D_801F3664[0]) / 5.0f;
            D_801F3604 = (point[1] - D_801F3664[1]) / 5.0f;
            D_801F0B80 = (point[2] - D_801F3664[2]) / 5.0f;
        }
    }
    {
        unsigned flags = D_801F365D;
        float step = D_801F0ADC;
        D_801F0DE0 = 2;
        D_801F365D = flags | 1;
        if (step != 0.0f && MAGNITUDE(step) < 0.02197265625f)
            D_801F0ADC = D_801F0ADC > 0.0f ? 0.02f : -0.02f;
    }
    FLOOR_STEP(D_801F0AE0);
    FLOOR_STEP(D_801F0AE4);
    FLOOR_STEP(D_801F0D8C);
    FLOOR_STEP(D_801F3604);
    FLOOR_STEP(D_801F0B80);
}
