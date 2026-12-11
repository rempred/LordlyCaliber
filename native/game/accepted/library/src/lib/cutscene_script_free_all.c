extern void *g_cutscene_script_cursor;
extern void *g_cutscene_script_stream;
extern void *g_cutscene_saved_script_stream;

extern void *resource_free(void *resource);

void cutscene_script_free_all(void)
{
    resource_free(g_cutscene_script_stream);
    resource_free(g_cutscene_saved_script_stream);
    g_cutscene_script_stream = 0;
    g_cutscene_saved_script_stream = 0;
    g_cutscene_script_cursor = 0;
}
