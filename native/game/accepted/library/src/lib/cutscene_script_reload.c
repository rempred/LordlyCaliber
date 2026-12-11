extern unsigned int *g_cutscene_script_stream;

extern void *resource_free(void *resource);
extern void cutscene_script_load(int selector, int continuation);

void cutscene_script_reload(int selector)
{
    resource_free(g_cutscene_script_stream);
    g_cutscene_script_stream = 0;
    cutscene_script_load(selector, 0);
}
