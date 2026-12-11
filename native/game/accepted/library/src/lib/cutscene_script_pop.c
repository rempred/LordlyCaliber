extern void *volatile g_cutscene_script_cursor;
extern void *volatile D_8022A954;
extern void *volatile g_cutscene_script_stream;
extern void *volatile g_cutscene_saved_script_stream;

extern void *resource_free(void *resource);

void cutscene_script_pop(void)
{
    void *saved0;
    void *saved1;

    resource_free(g_cutscene_script_stream);
    saved0 = D_8022A954;
    saved1 = g_cutscene_saved_script_stream;
    g_cutscene_script_stream = 0;
    g_cutscene_script_cursor = 0;
    g_cutscene_saved_script_stream = 0;
    g_cutscene_script_cursor = saved0;
    g_cutscene_script_stream = saved1;
}
