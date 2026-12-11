void func_000b34c4(float *outX, float *outY, int index) {
    float row = (float)(index / 6);
    float col = (float)(5 - (index % 6));

    *outX = (10.0f - (row * 36.0f)) + (col * 15.0f) + 0.5f;
    *outY = ((col * 25.0f) + -5.0f + (row * 10.0f) + 0.5f) - 72.0f;
}
