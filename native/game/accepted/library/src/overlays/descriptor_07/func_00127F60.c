extern const double D_801EE800;

float func_00127F60(float first, float second)
{
    float difference = first - second;
    float midpoint;

    if (!(difference > 0.0f)) {
        difference = -difference;
    }
    if (difference <= D_801EE800) {
        midpoint = (first + second) / 2.0f;
    } else {
        midpoint = (first + second + 1.0f) / 2.0f;
    }
    while (midpoint < 0.0f) {
        midpoint += 1.0f;
    }
    while (midpoint >= 1.0f) {
        midpoint -= 1.0f;
    }
    return midpoint;
}
