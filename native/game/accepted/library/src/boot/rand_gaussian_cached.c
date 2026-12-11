extern double D_800B17A0, D_800B17A8;
extern int D_800A88E0;
extern const double D_800AE3D0, D_800AE3D8, D_800AE3E0;
double rand_unit_double(void);
double func_0002d0f0(double value);
double __builtin_fsqrt(double value);
double sin(double angle);
double cos(double angle);

double rand_gaussian_cached(void)
{
    if (D_800A88E0 == 0) {
        D_800A88E0 = 1;
        D_800B17A0 = __builtin_fsqrt(func_0002d0f0(D_800AE3D0 - rand_unit_double()) * D_800AE3D8);
        D_800B17A8 = rand_unit_double() * D_800AE3E0;
        return D_800B17A0 * cos(D_800B17A8);
    } else {
        D_800A88E0 = 0;
        return D_800B17A0 * sin(D_800B17A8);
    }
}
