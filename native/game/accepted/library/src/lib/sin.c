extern double fabs_f64(double x);

double sin(double x)
{
    double square, correction;
    int periods = (int)((x >= 0.0 ? 0.5 : -0.5) + x / 3.141592653589793);

    x -= periods * 3.141592653589793;
    if (fabs_f64(x) > 2.220446049250313e-16) {
        square = x * x;
        correction = square * 2.811457254346e-15 + (-7.64716373182e-13);
        correction = correction * square + 1.605904383682e-10;
        correction = correction * square + (-2.505210838544e-8);
        correction = correction * square + 0.000002755731922399;
        correction = correction * square + (-0.0001984126984127);
        correction = correction * square + 0.008333333333333;
        correction = (correction * square + (-0.1666666666667)) * square;
        x = x * correction + x;
    }
    if (periods & 1) {
        return -x;
    }
    return x;
}
