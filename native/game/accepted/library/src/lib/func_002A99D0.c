typedef struct {
    unsigned char pad000[0x11C];
    float x, y, z;
} DispatchPosition;

extern float func_0002d3b0(float slope);
extern const double D_8023EBF0, D_8023EBF8, D_8023EC00, D_8023EC08;

float func_002A99D0(DispatchPosition *position, float x, float z)
{
    float angle;
    if (position->z < z) {
        angle = func_0002d3b0((position->x - x) / (position->z - z)) * D_8023EBF0 / D_8023EBF8;
    } else if (position->z > z) {
        angle = func_0002d3b0((position->x - x) / (position->z - z)) * D_8023EC00 / D_8023EC08 + D_8023EC00;
    } else {
        angle = position->x < x ? 90.0f : -90.0f;
    }
    if (angle < 0.0f) {
        angle += 360.0f;
    }
    return angle;
}
