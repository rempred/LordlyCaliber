extern float fabsf(float);
#pragma intrinsic (fabsf)

float fabs_f32(float x)
{
    return fabsf(x);
}
