#include "game/nu_cont_pak_file.h"
#include "game/nu_si_message.h"

s32 func_00027260(OSPfs *state);

s32 func_0001ace8(NUSiCommonMesg *message)
{
    NUContPakFile *file = message->dataPtr;
    return func_00027260(file->pfs);
}
