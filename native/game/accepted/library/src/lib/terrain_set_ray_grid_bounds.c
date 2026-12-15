/*
 * Set the active terrain map and maximum grid X for the ray test.
 * The caller supplies the last column index before testing the segment.
 */
extern int D_801AD580;
extern float D_801AD584;

void func_000F3E90(int map, int max_x)
{
    D_801AD580 = map;
    D_801AD584 = (float)max_x;
}
