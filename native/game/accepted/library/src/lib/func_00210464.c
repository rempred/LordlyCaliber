int func_00210464(int start, int end) {
    int sum = 0;

    if (start >= end) {
        do {
            sum += start;
            start--;
        } while (start >= end);
    }
    return sum;
}
