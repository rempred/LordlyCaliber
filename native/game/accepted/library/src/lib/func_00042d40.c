typedef unsigned char u8;
typedef signed short s16;
typedef struct {
    u8 b[16];
    s16 h;
} Opts42;
extern Opts42 D_800ABD80;
extern Opts42 D_800E9C08;
void func_00042800(void);
void save_encode_player_roster(void *buffer);
/* Copy the save options before encoding the 0x38-byte character table. */
void func_00042d40(void *save_buffer) {
    func_00042800();
    D_800E9C08 = D_800ABD80;
    save_encode_player_roster(save_buffer);
}
void save_encode_player_roster(void *save_buffer);
