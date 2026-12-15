/*
 * Release the stage map ring vertex buffer during scene cleanup.
 * Clear D_801F0CAC after returning the allocation to the resource pool.
 */
extern void *D_801F0CAC;
extern void *resource_free(void *resource);

void func_00113C60(void)
{
    resource_free(D_801F0CAC);
    D_801F0CAC = 0;
}
