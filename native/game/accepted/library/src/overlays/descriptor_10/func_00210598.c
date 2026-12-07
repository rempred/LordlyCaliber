extern double rand_gaussian_cached(void);
extern const double D_801D0678;

int func_00210598(int limit)
{
    int sample = (int)((unsigned)limit + 1u);

    while ((sample < (int)(0u - (unsigned)limit)) | (sample > limit)) {
        sample = (int)((rand_gaussian_cached() / D_801D0678) * limit);
    }
    return sample;
}
