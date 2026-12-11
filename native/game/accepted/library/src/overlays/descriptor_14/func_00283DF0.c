typedef signed int s32;
extern void *g_cutscene_script_stream;
extern void *g_cutscene_saved_script_stream;
s32 func_00283DF0(void)
{
  if (g_cutscene_saved_script_stream != ((void *) 0))
  {
    if (g_cutscene_saved_script_stream)
    {
      return 1;
    }
    else
    {
      return 1;
    }
  }
  return g_cutscene_script_stream == ((void *) 0);
}
