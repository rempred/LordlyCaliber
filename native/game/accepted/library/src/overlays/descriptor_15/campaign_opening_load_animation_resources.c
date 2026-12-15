/*
 * Load the opening script and shared animation resources.
 * Reserve the set cache and read the archive used by the slot loader.
 */
unsigned int resource_read_header_size(unsigned int);
void *resource_dma_read(void *buffer, unsigned int key);
typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
void * resource_alloc(unsigned int);
void *resource_free(void *ptr);
extern u8 *D_801B81B0;
void func_001D4F44(void);
void bzero(void *p, s32 n);
typedef struct {
    u8 pad0[4];
    u16 w;
    u16 h;
} Img1D4;
void * campaign_load_indexed_resource(int, int);
void func_001D4F44(void) {
    u32 *dir;
    u32 c;
    {
        u32 *d = resource_dma_read(((void *)0), 0x322952);
        (*(void * *)((u8 *)(D_801B81B0) + (0x82C))) = resource_dma_read(((void *)0), d[0x54 / 4]);
        resource_free(d);
    }
    (*(void * *)((u8 *)(D_801B81B0) + (0x814))) = resource_alloc(0x38);
    bzero((*(void * *)((u8 *)(D_801B81B0) + (0x814))), 0x38);
    dir = resource_alloc(resource_read_header_size(0x322952));
    resource_dma_read(dir, 0x322952);
    c = dir[0x34 / 4];
    resource_free(dir);
    dir = resource_alloc(resource_read_header_size(c));
    resource_dma_read(dir, c);
    (*(void * *)((u8 *)(D_801B81B0) + (0x818))) = dir;
    (*(void * *)((u8 *)(D_801B81B0) + (0x81C))) = campaign_load_indexed_resource(0x1BA6410, 0x74);
    (*(void * *)((u8 *)(D_801B81B0) + (0x820))) = campaign_load_indexed_resource(0x1BA6410, 0xFF);
    (*(void * *)((u8 *)(D_801B81B0) + (0x824))) = campaign_load_indexed_resource(0x1C2F008, 2);
    (*(void * *)((u8 *)(D_801B81B0) + (0x828))) = campaign_load_indexed_resource(0x1C2F008, 0x2A);
}
