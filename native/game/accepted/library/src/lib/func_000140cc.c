#include "common/mus_channel.h"

typedef struct {
    u16 wave;
    u16 envelope;
    u8 pan;
    u8 note;
} MusDrum;
typedef struct {
    u8 pad00[4];
    s32 count;
    s32 unk08;
    u32 *channels;
    u32 *volumes;
    u32 *pitchbends;
    u8 *envelopes;
    MusDrum *drums;
    u16 *wavetable;
    u32 master;
    s32 relocated;
} MusSong;
extern MusChannel *D_800B180C;
extern s32 D_800B1820;
extern void *D_800B1828;
s32 func_00013c74(MusSong *song, s32 index);
void func_00013b38(MusChannel *channel);

static inline void relocate_offsets(u32 base, s32 count, u32 *values)
{
    s32 i;
    u32 address = (u32)base;
    for (i = 0; i < count; ++i) {
        u32 offset = values[i];
        if (offset != 0) {
            values[i] = offset + address;
        }
    }
}

s32 func_000140cc(MusSong *song)
{
    s32 i, handle;
    u32 base = (u32)song;
    s32 count = song->count;
    MusChannel *channel;
    if (song->relocated == 0) {
        song->relocated = 1;
        relocate_offsets(base, 7, (u32 *)&song->channels);
        relocate_offsets(base, count, song->channels);
        relocate_offsets(base, count, song->volumes);
        relocate_offsets(base, count, song->pitchbends);
    }
    handle = D_800B1820++;
    channel = &D_800B180C[func_00013c74(song, -1)];
    func_00013b38(channel);
    channel->velon = 1;
    channel->unk74 = song;
    channel->unk00 |= 3;
    channel->unk04 = (s32)(channel->pbase = (u8 *)song->master);
    channel->handle = handle;
    for (i = 0; i < count; i++) {
        if (song->channels[i] != 0) {
            channel = &D_800B180C[func_00013c74(song, i)];
            func_00013b38(channel);
            channel->velon = 1;
            channel->unk74 = song;
            channel->unk00 |= 1;
            channel->pvolume = channel->pvolumebase = (u8 *)song->volumes[i];
            channel->ppitchbend = channel->ppitchbendbase = (u8 *)song->pitchbends[i];
            channel->unk04 = (s32)(channel->pbase = (u8 *)song->channels[i]);
            channel->handle = handle;
        }
    }
    D_800B1828 = 0;
    return handle;
}
