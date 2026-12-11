#include "game/cutscene_scene.h"

void cutscene_actor_set_alpha(s32 i, s32 v)
{
  s16 k;
  s16 end;
  unsigned short start;
  if (i == (-1))
  {
    start = 0;
    end = 28;
  }
  else
  {
    start = i;
    end = i - -1;
  }
  for (k = start; k < end; k++)
  {
    if (g_cutscene_scene_manager->actors[k] != ((void *) 0))
    {
      *((u8 *) (((u8 *) g_cutscene_scene_manager->actors[k]) + 0x13C)) = (u8)v;
    }
  }
}
