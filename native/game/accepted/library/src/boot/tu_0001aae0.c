#include "common/os_pfs.h"
#include "game/nu_cont_pak_file.h"
#include "game/nu_si_message.h"

typedef struct {
    NUContPakFile *file;
    s32 *max_files;
    s32 *used_files;
} NUContPakFileNumMesg;

extern struct MessageQueue D_800E9B88;
extern u16 D_800AA010;
extern u32 D_800AA014;

s32 func_00026f90(struct MessageQueue *queue, OSPfs *pfs, s32 channel);
s32 func_00026d80(OSPfs *pfs, s32 *bytes_not_used);
s32 func_000265e0(OSPfs *pfs, s32 file_no, u8 flag, s32 offset, s32 size, u8 *data_buffer);
s32 func_00026e90(OSPfs *pfs, s32 *max_files, s32 *files_used);
s32 func_00027260(OSPfs *state);

s32 func_0001aae0(NUSiCommonMesg *mesg)
{
    s32 result;
    NUContPakFile *file = mesg->dataPtr;

    file->type = 0;
    result = func_00026f90(&D_800E9B88, file->pfs, file->pfs->channel);
    if (!result) {
        file->type = 1;
    }
    return result;
}

s32 func_0001ab30(NUSiCommonMesg *mesg)
{
    NUContPakFreeMesg *freeMesg = mesg->dataPtr;
    return func_00026d80(freeMesg->file->pfs, &freeMesg->size);
}

s32 func_0001ab58(NUSiCommonMesg *mesg)
{
    NUContPakFileRWMesg *rwMesg = mesg->dataPtr;
    return func_000265e0(rwMesg->file->pfs, rwMesg->file->file_no, rwMesg->mode, rwMesg->offset,
                         rwMesg->size, rwMesg->buf);
}

s32 func_0001ab98(NUSiCommonMesg *mesg)
{
    NUContPakFileOpenMesg *openMesg = mesg->dataPtr;
    NUContPakFile *file = openMesg->file;
    s32 result;

    result = func_00026bc0(file->pfs, D_800AA010, D_800AA014, openMesg->noteName, openMesg->extName,
                           &file->file_no);
    if ((result == 5) && (openMesg->mode == 1)) {
        result = func_00025f90(file->pfs, D_800AA010, D_800AA014, openMesg->noteName, openMesg->extName,
                               openMesg->size, &file->file_no);
    }
    return result;
}

s32 func_0001ac50(NUSiCommonMesg *mesg)
{
    NUContPakFileOpenMesg *delMesg = mesg->dataPtr;
    return func_000263c0(delMesg->file->pfs, D_800AA010, D_800AA014, delMesg->noteName, delMesg->extName);
}

s32 func_0001ac90(NUSiCommonMesg *mesg)
{
    NUContPakFileStateMesg *stateMesg = mesg->dataPtr;
    return func_00026a20(stateMesg->file->pfs, stateMesg->file->file_no, stateMesg->state);
}

s32 func_0001acbc(NUSiCommonMesg *mesg)
{
    NUContPakFileNumMesg *numMesg = mesg->dataPtr;
    return func_00026e90(numMesg->file->pfs, numMesg->max_files, numMesg->used_files);
}

s32 func_0001ace8(NUSiCommonMesg *message)
{
    NUContPakFile *file = message->dataPtr;
    return func_00027260(file->pfs);
}
