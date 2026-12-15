/*
 * Transform a 3D point with a cutscene matrix, including translation.
 * Camera helpers use the resulting coordinates before projection.
 */
void func_002a3310(float x, float y, float z, void *output, void *transform) {
    float *point = output;
    float (*matrix)[4] = transform;

    point[0] = x * matrix[0][0] + y * matrix[1][0] + z * matrix[2][0] + matrix[3][0];
    point[1] = x * matrix[0][1] + y * matrix[1][1] + z * matrix[2][1] + matrix[3][1];
    point[2] = x * matrix[0][2] + y * matrix[1][2] + z * matrix[2][2] + matrix[3][2];
}
