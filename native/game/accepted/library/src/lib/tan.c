extern double sin(double x);
extern double cos(double x);

double tan(double x)
{
    double cosine, sine;
    int periods = (int)((x >= 0 ? 0.5 : -0.5) + x / 3.141592653589793);

    x -= periods * 3.141592653589793;
    if (x == 0) {
        return 0.0;
    }
    sine = sin(x);
    cosine = cos(x);
    if (cosine != 0) {
        return sine / cosine;
    }
    return 1.7976931348623157e308;
}
