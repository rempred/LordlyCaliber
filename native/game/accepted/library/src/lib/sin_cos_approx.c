extern const double D_800AE438, D_800AE440, D_800AE448, D_800AE450;
extern const double D_800AE458, D_800AE460, D_800AE468, D_800AE470;
extern const double D_800AE478, D_800AE480, D_800AE488, D_800AE490;
extern const double D_800AE498, D_800AE4A0;

static inline float positive_curve(float value, float square)
{
    float fourth;
    double result;
    float cube, fifth, sixth;
    double linear, quadratic, cubic, quartic, quintic, sextic;
    linear = value * D_800AE470;
    quadratic = square * D_800AE478;
    cube = square * value;
    cubic = cube * D_800AE480;
    fourth = square * square;
    sixth = fourth * square;
    quartic = fourth * D_800AE488;
    sextic = sixth * D_800AE4A0;
    fifth = fourth * value;
    quintic = fifth * D_800AE498;
    result = linear;
    result += D_800AE490;
    result += quadratic;
    result += cubic;
    result += quartic;
    result += quintic;
    result += sextic;
    return result;
}

float sin_cos_approx(float value)
{
    float square, fourth;
    if (value == 0.0f) {
        return 1.0f;
    }
    if (value > 0.0f) {
        square = value * value;
        return positive_curve(value, square);
    } else {
        value = -value;
        square = value * value;
        fourth = square * square;
        return D_800AE458 / (value * D_800AE438 + D_800AE458 + square * D_800AE440 +
                            (square * value) * D_800AE448 + fourth * D_800AE450 +
                            (fourth * value) * D_800AE460 + (fourth * square) * D_800AE468);
    }
}
