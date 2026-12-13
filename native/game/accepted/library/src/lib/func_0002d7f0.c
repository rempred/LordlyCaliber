extern double fabs_f64(double x);

double func_0002d7f0(double y, double x)
{
    double ratio, angle, fraction = 0;
    int step;

    if (x == 0 && y == 0) {
        return 0.0;
    }
    if (x == 0) {
        if (y > 0) {
            return 1.5707963267948966;
        }
        return -1.5707963267948966;
    }

    ratio = y / x;
    angle = fabs_f64(ratio) <= 1 ? ratio : 1 / ratio;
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
