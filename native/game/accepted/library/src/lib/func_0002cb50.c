float func_0002cb50(float x, float *integer_part)
{
    double whole = (int)x;

    *integer_part = whole;
    return x - whole;
}
