extern float sqrtf(float);
/* This entry depends on IDO expanding the intrinsic to a single instruction. */
#pragma intrinsic (sqrtf)

float sqrtf(float x)
{
    return sqrtf(x);
}
