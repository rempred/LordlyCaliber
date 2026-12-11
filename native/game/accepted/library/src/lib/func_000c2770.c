typedef unsigned char u8;
typedef signed int s32;
u8 army_org_validate_member_move(void);
extern u8 D_801EF487[];
s32 func_000c2770(u8 *out) {
    u8 r;
    u8 none;
    *out = 0;
    r = army_org_validate_member_move();
    none = r == 0;
    if (!none) {
        *out = D_801EF487[r];
    }
    return none;
}
