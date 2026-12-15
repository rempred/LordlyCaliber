/*
 * Cap a value at the caller's limit. The army roster uses a limit of 999
 * when drawing stats that include preview equipment bonuses.
 */
int func_00090e40(int value, int limit) {
    int result = value;

    if (limit < result) {
        result = limit;
    }
    return result;
}
