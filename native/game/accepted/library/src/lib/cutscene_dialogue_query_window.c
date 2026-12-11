#include "game/cutscene_dialogue_handlers.h"

/* Window query entry in dialogue overlay 4. */
#include "game/ovl04_window.h"

s32 cutscene_dialogue_query_window(s32 operand)
{
    return (u8)func_000fa314((u8)operand);
}
