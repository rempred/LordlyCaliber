typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;

extern s32 g_cutscene_script_cursor;
extern s32 D_8022A954;
extern u32 *g_cutscene_script_stream;
extern u32 *g_cutscene_saved_script_stream;
extern u16 D_80196F60[];

void *func_8009DBB8(void *destination, u32 resource);
void *func_800712C4(void *pointer);
u32 func_8009DAF4(u32 resource);
void *func_80070F30(u32 size);
u32 func_8007A7E0(const u8 *source);
u32 func_8007A110(u8 *destination, const u8 *source);

void cutscene_script_load(s32 selector, s32 continuation)
{
    u32 *table;
    u32 resource;
    u8 *compressed;
    u32 decoded_size;
    u32 word_count;
    u32 index;
    u32 *word;
    u32 mask;
    u32 tag;
    u16 *translations;
    u32 unused[2];

    if (continuation == 0) {
        table = func_8009DBB8(0, 0x019A8804);
        if (g_cutscene_script_stream != 0) {
            func_800712C4(g_cutscene_script_stream);
        }
        if (g_cutscene_saved_script_stream != 0) {
            func_800712C4(g_cutscene_saved_script_stream);
        }
        g_cutscene_saved_script_stream = 0;
    } else {
        if ((g_cutscene_saved_script_stream != 0) && (g_cutscene_script_stream != 0)) {
            func_800712C4(g_cutscene_script_stream);
        } else {
            D_8022A954 = g_cutscene_script_cursor;
            g_cutscene_saved_script_stream = g_cutscene_script_stream;
        }
        table = func_8009DBB8(0, 0x0189099E);
    }

    resource = table[selector];
    compressed = func_80070F30(func_8009DAF4(resource));
    func_8009DBB8(compressed, resource);
    decoded_size = func_8007A7E0(compressed);
    g_cutscene_script_stream = func_80070F30(decoded_size);
    func_8007A110((u8 *)g_cutscene_script_stream, compressed);
    func_800712C4(compressed);
    func_800712C4(table);

    word_count = decoded_size >> 2;
    index = 0;
    if (word_count != 0) {
        mask = ~0xFF;
        tag = 0x08880000;
        translations = D_80196F60;
        word = g_cutscene_script_stream;
        do {
            u32 value = *word;
            index++;
            if ((value & mask) == tag) {
                *word = translations[value & 0xFF];
            }
            word++;
        } while (index < word_count);
    }
    g_cutscene_script_cursor = 0;
}
