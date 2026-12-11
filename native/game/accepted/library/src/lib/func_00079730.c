#include "game/battle_clash.h"
#include "game/cold_boot_loader_79730.h"
#include "game/character_record.h"
#include "game/sound_channel_table.h"
#include "game/story_event_entry.h"

extern SoundChannel g_bgm_sound_channel[];
extern u8 D_801936A7;
extern u8 D_80196A9A, D_80196AA5, D_80196AEA, D_80196AEB;
extern u16 D_80196A9C[4];
void memset_00023780(void *destination, s32 size);
void *resource_alloc(u32 size);
void *resource_free(void *allocation);
void *resource_load_decompressed(u32 resource);
u32 resource_read_header_size(u32 resource);
void *resource_dma_read(void *destination, u32 resource);
void func_00048294(void);
void func_0007e148(void);
void army_clear_scenario_records(void);
void func_00051cc0(void);
void func_000837f0(void);
void func_000225d0(void *matrix, float, float, float, float, float, float, float);
void func_000210c0(void *matrix, float, float, float, float, float, float, float, float, float);
void guMtxIdent(void *matrix);
void func_0007e2e4(void);
#define FIELD(type, offset) (*(type *)((u8 *)D_80197AF8 + (offset)))

void func_00079730(void)
{
    u32 modeValue;
    Loader79730State *state;
    u8 reset = 0;
    s32 i, j;
    u32 *directory, *output;
    u32 colorKey, alphaKey;
    u8 *colorImage, *alphaImage, *alpha;
    u16 *palette;
    u8 *row, *indices;
    volatile u8 *mode;

    if (g_bgm_sound_channel[0].saved[0] != 7) {
        func_800EA6B0(g_bgm_sound_channel, 6, 10);
    }
    memset_00023780(&g_battle_clash_descriptor, 0x1C);
    D_80197AF8 = resource_alloc(0x470);
    memset_00023780(D_80197AF8, 0x470);
    FIELD(s16, 0x1CA) = FIELD(s16, 0x1C4) = D_80197AF8->radiusScale = FIELD(s16, 0x1C8) = 0;
    D_80197AF8->buffer00 = resource_load_decompressed(0x01D91CF6);
    D_80197AF8->buffer04 = resource_load_decompressed(0x01DD2486);
    D_80197AF8->buffer28 = resource_load_decompressed(0x01DC2EE8);
    D_80197AF8->buffer0C = resource_load_decompressed(0x01DC873E);
    D_80197AF8->buffer10 = resource_load_decompressed(0x01DCB92C);
    D_80197AF8->buffer38 = resource_load_decompressed(0x01DDBDBE);
    D_80197AF8->palette = resource_load_decompressed(0x01DD375A);
    D_80197AF8->buffer2C = resource_load_decompressed(0x01DDDB12);
    D_80197AF8->buffer24 = resource_load_decompressed(0x01DF98EA);
    directory = resource_alloc(resource_read_header_size(0x01DEA00A));
    resource_dma_read(directory, 0x01DEA00A);
    D_80197AF8->buffer18 = resource_load_decompressed(directory[0]);
    D_80197AF8->buffer14 = resource_load_decompressed(directory[9]);
    resource_free(directory);
    directory = resource_alloc(resource_read_header_size(0x01DEC07C));
    resource_dma_read(directory, 0x01DEC07C);
    D_80197AF8->buffer20 = resource_load_decompressed(directory[0]);
    D_80197AF8->buffer1C = resource_load_decompressed(directory[9]);
    resource_free(directory);

    D_80197AF8->buffer34 = resource_alloc(0x18000);
    if (g_player_character_records[1].record.primary_class_id == 0x53) {
        colorKey = 0x01DD7E60;
        alphaKey = 0x01DDA29E;
    } else {
        colorKey = 0x01DD40CA;
        alphaKey = 0x01DD640E;
    }
    output = D_80197AF8->buffer34;
    colorImage = resource_load_decompressed(colorKey);
    indices = (u8 *)((u16 *)colorImage + 256);
    palette = (u16 *)colorImage;
    alphaImage = resource_load_decompressed(alphaKey);
    alpha = alphaImage;

    for (i = 0, row = indices; i < 0x300; i++, row += 32) {
        for (j = 0; j < 32; j++) {
            u16 color = palette[row[j]];
            u32 opacity = *alpha++;
            *output++ = ((u32)(color & 0xF800) << 16) | ((color & 0x7C0) << 13) |
                        ((color & 0x3E) << 10) | opacity;
        }
    }
    resource_free(alphaImage);
    resource_free(colorImage);
    func_00047ee0(0x43, 3);
    FIELD(u8, 0xE5) = 1;
    D_80197AF8->alpha = 0;
    {
        Loader79730State *pathState = D_80197AF8;
        D_80197AF8->direction = 0;
        pathState->field1D8 = 0;
        pathState->pathIndex = -1;
        FIELD(u8, 0x50) = 1;
    }
    D_80197AF8->offsetX = D_80196A9C[2];
    D_80197AF8->offsetY = D_80196A9C[3];
    D_80197AF8->x = D_80196A9C[0];
    D_80197AF8->y = D_80196A9C[1];
    FIELD(float, 0xF0) = 0;
    FIELD(float, 0xF4) = -100.0f;
    FIELD(float, 0xF8) = 25.0f;
    FIELD(s32, 0xFC) = 0;
    FIELD(s32, 0x100) = 0;
    FIELD(s32, 0x104) = 0;
    D_80197AF8->selection = 0;
    func_00048294();
    func_0007e148();
    for (i = 0; i < 40; i++) {
        D_80197AF8->nodes[i] = i;
    }
    D_80197AF8->nodes[D_80196AEA] = D_80196AEB;
    if (D_80196A9A == 0) {
        D_801936A7 = 0xFF;
        D_80196A9A = 0xA4;
        reset++;
    } else if (D_80196A9A & 0x80) {
        army_clear_scenario_records();
    }
    mode = &D_80196A9A;
    FIELD(u8, 0xE6) = 0;
    if (*mode & 0x80) {
        D_80196AA5 = 1;
    }
    if (D_80196AA5) {
        FIELD(u8, 0xE6)++;
    }
    func_0007dc00(*mode >> 7);
    *mode = modeValue = *mode & 63;
    state = D_80197AF8;
    *((u8 *)state + 0xA0) = modeValue;
    D_80197AF8->referenceX = D_801A7510[*mode - 1].x;
    D_80197AF8->referenceY = D_801A7510[*mode - 1].y;
    if (reset) {
        *mode = 0;
    }
    func_00051cc0();
    func_000837f0();
    func_000225d0((u8 *)D_80197AF8 + 0x208, -160, 160, -120, 120, -10, 100, 1);
    func_000210c0((u8 *)D_80197AF8 + 0x248, 0, 0, -10, 0, 0, 0, 0, 1, 0);
    guMtxIdent((u8 *)D_80197AF8 + 0x288);
    func_0007e2e4();
}
