double cos(double x)
{
    int periods = (int)((x >= 0.0 ? 0.5 : -0.5) + x / 3.141592653589793);
    double square;

    x -= periods * 3.141592653589793;
    square = x * x;
    x = 1.0 - square / 2 + square * square *
        (0.04166666666667 + square *
        (-0.001388888888889 + square *
        (0.00002480158730159 + square *
        (-2.755731922399e-7 + square *
        (2.087675698787e-9 + square *
        (-1.147074559773e-11 + square * 4.779477332387e-14))))));
    if (periods & 1) {
        return -x;
    }
    return x;
}
