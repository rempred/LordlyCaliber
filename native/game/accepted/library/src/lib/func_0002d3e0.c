extern float fabs_f32(float x);

float func_0002d3e0(float y, float x)
{
    float ratio, angle, fraction;
    int step;

    if (x == 0 && y == 0) {
        return 0;
    }
    if (x == 0) {
        if (y > 0) {
            return 1.5707963267948966f;
        }
        return -1.5707963267948966f;
    }

    fraction = 0;
    ratio = y / x;
    angle = fabs_f32(ratio) <= 1 ? ratio : 1 / ratio;
    for (step = 14; step > 0; step--) {
        fraction = step * step * angle * angle / (2 * step + 1 + fraction);
    }
    angle = angle / (1 + fraction);
    if (ratio > 1) {
        angle = 1.5707963267948966 - angle;
    }
    if (ratio < -1) {
        angle = -1.5707963267948966 - angle;
    }
    if (x > 0) {
        return angle;
    }
    if (y > 0) {
        return angle + 3.141592653589793;
    }
    return angle - 3.141592653589793;
}
