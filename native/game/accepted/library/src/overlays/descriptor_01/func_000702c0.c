#include "game/ovl01_sprite.h"

extern u8 D_8019A570[];
void *resource_alloc(u32);
void *resource_free(void *);
void bzero(void *, s32);

static inline void read_frames(u8 *streams, u32 group, u32 *frames)
{
    u32 i, count;
    u8 *command;

    command = streams + ((u32 *)streams)[group];
    /* Preserve the order of the two default frame stores. */
    ((volatile u32 *)frames)[1] = 0;
    ((volatile u32 *)frames)[0] = 0;
    count = *command++;
    for (i = 0; i < count; i++) {
        if (command[0] == 1) {
            frames[0] = command[1];
            break;
        }
        command += D_8019A570[*command];
    }
    command = streams + ((u32 *)streams)[group + 38];
    count = *command++;
    for (i = 0; i < count; i++) {
        if (command[0] == 1) frames[1] = command[1];
        command += D_8019A570[*command];
    }
    command = streams + ((u32 *)streams)[group + 10];
    count = *command++;
    for (i = 0; i < count; i++) {
        if (command[0] == 1) {
            frames[2] = command[1];
            break;
        }
        command += D_8019A570[*command];
    }
}

static inline void release_model(Model6E *model)
{
    u32 part;
    for (part = 0; part < model->count; part++) resource_free(model->parts[part]);
    resource_free(model->p08);
    resource_free(model->p44);
    resource_free(model->p40);
    resource_free(model->p50);
    resource_free(model->p28);
}

SpriteTable *func_000702c0(s32 primary, s32 secondary, s32 variant, s32 side,
                           s32 palette, u32 count, s32 mode)
{
    Model6E storage;
    u32 frames[3];
    Model6E *model;
    SpriteTable *table;
    u8 *streams;

    model = func_0006fe44(&storage, primary, secondary, variant, side, palette);
    if (!model) return 0;
    table = resource_alloc(sizeof(*table));
    bzero(table, sizeof(*table));
    streams = model->p40;
    read_frames(streams, 0, frames);
    if (!func_0006fa94(&table->entries[0], model, primary, secondary, variant, side, palette,
                       mode ? (mode == 1 ? frames[1] : frames[2]) : frames[0], mode == 1)) {
        func_000708f0(table);
        release_model(model);
        return 0;
    }
    table->count++;
    if (secondary == 10 || secondary == 25 || secondary == 123) {
        read_frames(streams, 50, frames);
        if (!func_0006fa94(&table->entries[1], model, primary, secondary, variant, side,
                           palette, frames[0], mode == 1)) {
            func_000708f0(table);
            release_model(model);
            return 0;
        }
        table->entries[1].x = 10;
        table->entries[1].y = 3;
        table->count++;
    }
    if (primary == 1 && count >= 2) {
        if (count >= 2) {
            func_0006fa94(&table->entries[1], model, primary, secondary, variant, side, palette,
                          frames[0], mode == 1);
            table->entries[0].x = 8;
            table->entries[0].y = -8;
            table->entries[1].x = -10;
            table->entries[1].y = -3;
            table->count++;
        }
        if (count >= 3) {
            func_0006fa94(&table->entries[2], model, primary, secondary, variant, side, palette,
                          frames[0], mode);
            table->entries[0].x = 8;
            table->entries[0].y = -10;
            table->entries[1].x = -12;
            table->entries[1].y = -5;
            table->entries[2].x = 2;
            table->entries[2].y = 0;
            table->count++;
        }
    }
    release_model(model);
    return table;
}
