extern float func_80092DB0(float x);
extern float func_800907F0(float x);

float func_0002d220(float x)
{
    float cosine, sine;
    int periods = (int)((x >= 0 ? 0.5 : -0.5) + x / 3.141592653589793);

    x -= periods * 3.141592653589793;
    if (x == 0) {
        return 0.0;
    }
    sine = func_80092DB0(x);
    cosine = func_800907F0(x);
    if (cosine != 0) {
        return sine / cosine;
    }
    /* Largest finite binary32 value. IDO as1 warns even at this endpoint. */
    return 3.4028234663852886e38;
}
