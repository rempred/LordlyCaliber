int memcmp_0002cc90(void *left, void *right, int count)
{
    const unsigned char *first = left;
    const unsigned char *second = right;

    while (count) {
        if (*first != *second) {
            return *first - *second;
        }
        first++;
        second++;
        count--;
    }
    return 0;
}
