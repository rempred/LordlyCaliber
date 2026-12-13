#include "common/bcopy.h"
#include "game/nu_cont_pak_file.h"
#include "game/nu_si_message.h"

s32 func_0001a0f8(NUScMsg mesg, void *dataPtr);
void bzero(void *destination, int length);

void func_0001b070(NUContPakFile *file)
{
    file->error = func_0001a0f8(0x208, file);
}

static inline s32 send_open_request(NUContPakFile *file, u8 *name, u8 *extension, s32 size, u32 mode,
                                    const u8 *noteName, const u8 *extName,
                                    NUContPakFileOpenMesg *request)
{
    bcopy(noteName, name, 16);
    bzero(extension, 4);
    extension[0] = extName[0];
    request->file = file;
    request->noteName = name;
    request->extName = extension;
    request->size = size;
    request->mode = mode;
    return func_0001a0f8(0x203, request);
}

void func_0001b0a0(NUContPakFile *file, u8 *noteName, u8 *extName, u32 mode, s32 size)
{
    NUContPakFileOpenMesg request;
    u8 name[16];
    u8 extension[4];

    if (file->type != 0) {
        file->error = send_open_request(file, name, extension, size, mode,
                                        noteName, extName, &request);
    } else {
        file->error = 1;
    }
}
