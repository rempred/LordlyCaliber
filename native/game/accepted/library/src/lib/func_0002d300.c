extern float fabs_f32(float x);
extern float sqrtf(float x);
extern double func_0002d7f0(double y, double x);

float func_0002d300(float x)
{
    float complement;

    if (fabs_f32(x) > 1.0f) {
        return 0;
    }
    complement = sqrtf(1.0f - x * x);
    if (complement != 0) {
        return 1.5707963267948966 - func_0002d7f0(x, complement);
    }
    if (x > 0) {
        return 0;
    }
    return 3.141592653589793f;
}
