#include "game/boot_archive_record.h"

typedef struct {
    u8 reserved[0x1A0];
    void *asset_1A0;
    u8 reserved_1A4[0x98];
    u16 field_23C;
    u8 reserved_23E[0x10E];
    u8 *text;
    u8 reserved_350[0x10];
    u32 text_size;
    u8 reserved_364[8];
    u8 *image;
    u8 reserved_370[0x254];
    void *asset_5C4, *asset_5C8;
    u8 reserved_5CC[0x40];
    void *asset_60C;
    s16 field_610, field_612;
    u8 reserved_614[0x3C];
    u16 flags;
    s16 field_652;
    u8 saved_654, saved_655;
    s16 fade;
} BootContext;

extern BootContext *D_801EFE48;
extern ResourceArchiveTemplate D_801F0490;
extern u8 D_801976DA[], D_800E9C12[], D_801CEAAE, D_801CEAAD, D_801CEAAC;
void *resource_alloc(u32);
void bzero(void *, s32);
void *func_0023D090(s32);
void func_0023E494(void);
u32 resource_read_header_size(u32);
void *resource_dma_read(void *, u32);
void *resource_free(void *);
void func_0023E9E0(u8 **);
void func_00050604(void);

static inline void init_template(ResourceArchiveTemplate *out)
{
    *out = D_801F0490;
}

static inline void load_first(s32 handle)
{
    BootContext *context = D_801EFE48;
    context->asset_1A0 = func_0023D090(handle);
}

static inline void load_text(s32 handle)
{
    BootContext *context;
    ResourceArchiveTemplate arc, req;
    init_template(&arc);
    init_template(&req);
    context = D_801EFE48;
    arc.input.size = resource_read_header_size(handle);
    arc.input.buffer = resource_alloc(arc.input.size);
    resource_dma_read(arc.input.buffer, handle);
    boot_resource_archive_load_many(&arc.input, &req.request, 1);
    resource_free(arc.input.buffer);
    context->text_size = req.request.size;
    context->text = req.request.buffer;
}

static inline void load_image(s32 handle)
{
    BootContext *context = D_801EFE48;
    context->asset_60C = func_0023D090(handle);
    context->field_610 = 200;
    context->field_612 = 0;
}

void func_002410A0(void)
{
    D_801EFE48 = resource_alloc(sizeof(BootContext));
    bzero(D_801EFE48, sizeof(BootContext));
    load_first(0x36BC52);
    func_0023E494();
    load_text(0x36A070);
    func_0023E9E0(&D_801EFE48->image);
    load_image(0x36AB9C);
    {
        BootContext *first = D_801EFE48;
        void *asset = func_0023D090(0x36AA92);
        BootContext *second = D_801EFE48;
        first->asset_5C4 = asset;
        second->asset_5C8 = func_0023D090(0x1DD375A);
    }
    D_801EFE48->saved_654 = *D_801976DA;
    *D_801976DA = 24;
    D_801EFE48->saved_655 = *D_800E9C12;
    *D_800E9C12 = 1;
    D_801CEAAC = D_801CEAAD = D_801CEAAE = 0;
    D_801EFE48->fade = 255;
    D_801EFE48->field_23C = 0;
    D_801EFE48->flags |= 1;
    func_00050604();
}
