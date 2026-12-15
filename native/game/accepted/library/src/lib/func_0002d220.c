extern float sinf(float x);
extern float func_00020bf0(float x);

float func_0002d220(float x)
{
    float cosine, sine;
    int periods = (int)((x >= 0 ? 0.5 : -0.5) + x / 3.141592653589793);

    x -= periods * 3.141592653589793;
    if (x == 0) {
        return 0.0;
    }
    sine = sinf(x);
    cosine = func_00020bf0(x);
    if (cosine != 0) {
        return sine / cosine;
    }
    /* Largest finite binary32 value. IDO as1 warns even at this endpoint. */
    return 3.4028234663852886e38;
}
