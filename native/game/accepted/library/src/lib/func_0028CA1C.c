#include "game/cutscene_sprite_subject.h"
#include "game/cutscene_path_points.h"

extern void *resource_dma_read(void *buffer, u32 key);
extern u32 func_8007A7E0(const u8 *source);
extern u32 boot_lzss_decompress(u8 *dst, const u8 *source);
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *buffer);
extern void *func_0002CD70(void *dst, s32 value, u32 bytes);
extern void bzero(void *dst, s32 bytes);
extern s32 event_flag_test(s16 flag);
extern void func_0028C014(void);
extern u8 D_8023E5A0[];

void func_0028CA1C(s16 scene_id) {
    u32 *archive;
    u8 *buffer;
    u16 *cursor;
    s32 slot, entry;
    s32 point_count;
    u8 id;
    u16 flags = 0;

    archive = resource_dma_read(0, 0x01A8E8FE);
    for (entry = 0; entry < 10; entry++) {
        u8 *image;
        buffer = resource_dma_read(0, archive[entry + 1]);
        image = resource_alloc(func_8007A7E0(buffer));
        g_cutscene_panel_position_state->subjects[0x208 / 4 + entry] = (PanelSubject *)image;
        boot_lzss_decompress(image, buffer);
        resource_free(buffer);
    }

    buffer = resource_dma_read(0, archive[0]);
    resource_free(archive);
    archive = (u32 *)buffer;
    buffer = resource_alloc(func_8007A7E0((u8 *)archive));
    boot_lzss_decompress(buffer, (u8 *)archive);
    resource_free(archive);
    cursor = (u16 *)(buffer + (((u16 *)buffer)[0] & 0xFFFE));
    for (id = 0; id < 47; id++) {
        D_8023E5A0[id] = *cursor++;
    }
    cursor = (u16 *)(buffer + (((u16 *)buffer)[scene_id + 1] & 0xFFFE));
    ((u8 *)g_cutscene_panel_position_state)[0x240] = *cursor++;
    ((u8 *)g_cutscene_panel_position_state)[0x241] = *cursor++;
    ((u8 *)g_cutscene_panel_position_state)[0x242] = *cursor++;
    ((u8 *)g_cutscene_panel_position_state)[0x243] = *cursor++;
    ((u8 *)g_cutscene_panel_position_state)[0x244] = *cursor++;
    ((u8 *)g_cutscene_panel_position_state)[0x245] = *cursor++;
    *(s32 *)((u8 *)g_cutscene_panel_position_state + 0x230) = (((u8 *)g_cutscene_panel_position_state)[0x244] + 5) * 60;
    *(s32 *)((u8 *)g_cutscene_panel_position_state + 0x234) = (((u8 *)g_cutscene_panel_position_state)[0x245] + 3) * 72;
    cursor++;

    slot = 0;
    do {
        PanelSpriteSubject *sprite = resource_alloc(sizeof(PanelSpriteSubject));
        PanelSubject *subject;
        g_cutscene_panel_position_state->subjects[slot] = (PanelSubject *)sprite;
        subject = &sprite->subject;
        subject->pad00[1] = 255;
        subject->pad00[4] = *cursor++;
        subject->pad00[5] = *cursor++;
        subject->field2C = *cursor++;
        subject->pad00[6] = *cursor++;
        subject->pad00[0] = (*cursor++ >> 12) & 7;
        subject->pad00[2] = *cursor++;
        subject->pad00[3] = *cursor++;
        subject->pad00[7] = *cursor++;
        func_0002CD70(subject->pad00 + 8, 255, 12);
        func_0002CD70(subject->pad00 + 20, 255, 24);
        sprite->sprite = 0;
        sprite->pixels = 0;
        for (entry = 0; entry < subject->pad00[7]; entry++) {
            subject->pad00[8 + entry] = *cursor++;
            ((u16 *)(subject->pad00 + 20))[entry] = *cursor++;
        }
        if (*cursor == 0xFFFE) {
            break;
        }
        slot++;
    } while (slot < 50);
    cursor++;

    slot = 0;
    do {
        u8 *path;
        g_cutscene_panel_position_state->subjects[50 + slot] = (PanelSubject *)(path = resource_alloc(0x82));
        path[0x80] = 255;
        entry = *cursor++;
        path[0x81] = entry >> 8;
        point_count = (u8)*cursor++;
        entry = 0;
        func_0002CD70(((CutscenePathPoints *)path)->columns, 255, 16);
        func_0002CD70(((CutscenePathPoints *)path)->rows, 255, 16);
        func_0002CD70(((CutscenePathPoints *)path)->first_directions, 0, 16);
        func_0002CD70(((CutscenePathPoints *)path)->second_directions, 0, 16);
        for (; entry < point_count; entry++) {
            u8 *point = entry + path;
            point[0x60] = *cursor++;
            point[0x70] = *cursor++;
            point[0x40] = *cursor;
            if (entry == 0) {
                flags = *cursor;
            }
            cursor++;
            point[0x50] = *cursor++;
        }
        if ((flags & 0x100) && !event_flag_test(12)) {
            resource_free(g_cutscene_panel_position_state->subjects[50 + slot]);
            g_cutscene_panel_position_state->subjects[50 + slot] = 0;
        }
        if (*cursor == 0xFFFD) {
            break;
        }
        slot++;
    } while (slot < 40);
    cursor++;

    slot = 0;
    do {
        u8 *area = resource_alloc(10);
        g_cutscene_panel_position_state->subjects[90 + slot] = (PanelSubject *)area;
        area[9] = 255;
        area[0] = *cursor++;
        area[1] = *cursor++;
        area[2] = *cursor++;
        area[3] = *cursor++;
        area[8] = (*cursor++ >> 12) & 7;
        if (*cursor == 0xFFFA) {
            break;
        }
        slot++;
    } while (slot < 10);
    cursor++;

    entry = 0;
    do {
        u8 *marker;
        g_cutscene_panel_position_state->subjects[100 + entry] = resource_alloc(0x65);
        marker = (u8 *)g_cutscene_panel_position_state->subjects[100 + entry];
        bzero(marker, 0x65);
        marker[0x64] = 255;
        for (slot = 0; slot < 20; slot++) {
            marker[slot] = *cursor++;
            marker[20 + slot] = *cursor++;
            marker[80 + slot] = *cursor++;
            if (marker[80 + slot] == 0) {
                if (!slot) {
                    resource_free(g_cutscene_panel_position_state->subjects[100 + entry]);
                    g_cutscene_panel_position_state->subjects[100 + entry] = 0;
                }
                break;
            }
        }
        if (*cursor == 0xFFFC) {
            break;
        }
        entry++;
    } while (entry < 10);

    resource_free(buffer);
    func_0028C014();
}
