typedef struct {
    double x, y, z, offset;
} Plane;
extern Plane *D_801D07F0;
int func_001FF2F0(short x, short z, int first, int second, int limit);

float func_001FF5EC(short x, short z, int first, int second, int limit)
{
    int index;
    float result = 0.0f;
    double value, length, dx, dy, dz;
    Plane *plane;
    z = -z;
    index = func_001FF2F0(x, z, first, second, limit);
    if (index == limit) {
        if (x > 170) x = 170;
        if (x < -170) x = -170;
        if (z > 57) z = 57;
        if (z < -57) z = -57;
        index = func_001FF2F0(x, z, first, second, limit);
    }
    if (index != limit) {
        double zero = 0.0;
        plane = &D_801D07F0[index];
        length = plane->x * plane->x + plane->y * plane->y + plane->z * plane->z;
        value = plane->x * x + plane->z * z + plane->offset;
        if (value > zero) {
            dy = value * -plane->y / length;
            dx = value * -plane->x / length;
            dz = value * -plane->z / length;
        } else {
            dy = -value * plane->y / length;
            dx = -value * plane->x / length;
            dz = -value * plane->z / length;
        }
        /* This final scope preserves KMC's allocation of the projected components. */
        do {
            if (dy != zero)
                result = (dx * dx + dz * dz) / dy + dy;
        } while (0);
    }
    return result;
}
