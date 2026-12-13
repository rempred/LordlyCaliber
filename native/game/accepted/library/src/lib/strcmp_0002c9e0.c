int strcmp_0002c9e0(const unsigned char *left, const unsigned char *right)
{
    unsigned char right_byte, left_byte;

    do {
        left_byte = *left++;
        right_byte = *right++;
        if (left_byte != right_byte) {
            return left_byte - right_byte;
        }
    } while (left_byte);
    return 0;
}
