double func_0002d0f0(double x)
{
    double result, ratio, power;
    int denominator;

    if (x < 0) {
        return 0.0;
    }
    if (x == 0) {
        return 0.0;
    } else {
        result = 0;
    }
    while (x >= 2) {
        x /= 2;
        result += 0.6931471805599453;
    }
    while (x < 1) {
        x *= 2;
        result -= 0.6931471805599453;
    }

    ratio = (x - 1) / (x + 1);
    power = 2 * ratio;
    ratio *= ratio;
    denominator = 1;
    do {
        x = result;
        result += power / denominator;
        power *= ratio;
        denominator += 2;
    } while (result != x);
    return result;
}
