/*
 * Scrolling captions and stored slide playback for descriptor 15.
 *
 * D_801B94B8 owns the scene. Its primary task reads Descriptor15Cue rows from
 * D_801B8D00 into 20 display slots. Its secondary task advances seven slides using
 * D_801B94A8. Each task keeps its own data at offset 0x18 and selects the shared
 * interpolation target before stepping a fade.
 *
 * Edit cue spacing and slide durations together. The primary task prepares slides 0
 * through 3 up front, then builds one more after each kind 7 pair. Playback never
 * checks readiness. Slides 5 and 6 reuse the storage for 0 and 1, so schedule each
 * replacement after the old image leaves the blend.
 */

#include "common/bcopy.h"
#include "game/boot_archive_record.h"
#include "game/boot_mode_message_fields.h"
#include "game/combat_draw_commands.h"
#include "game/descriptor_15_frame.h"
#include "game/descriptor_15_image.h"
#include "game/descriptor_15_image_slots.h"
#include "game/descriptor_15_palettes.h"
#include "game/descriptor_15_tasks.h"
#include "game/display_list_cursor.h"
#include "game/loader_2447a0_texture.h"
#include "game/sound_channel_services.h"

/* === Playback records and scene resources === */

typedef struct {
    s16 index;
    u8 pad02[2];
    s32 delay;
    s16 first, second;
} Descriptor15Fade;

typedef struct {
    u8 *text;
    s16 x, y;
    s16 alpha;
    u8 kind;
    u8 flags;
} Descriptor15Caption;

typedef struct {
    s32 index;
    s32 delay;
    Descriptor15Caption *captions;
} Descriptor15Sequence;

typedef struct {
    const char *text;
    u8 kind;
    u8 pad05[3];
    s32 delay;
} Descriptor15Cue;

/* Credits use offsets into this string pool in reverse display order. */
static const char s_credit_by[12] = "      by";
static const char s_credit_presented[12] = "Presented";
static const char s_credit_planning_and_development[24] = "Planning & Development";
static const char s_credit_makoto_tokugawa[16] = "Makoto Tokugawa";
static const char s_credit_producer[12] = "Producer";
static const char s_credit_takayuki_yasumitsu[20] = "Takayuki Yasumitsu";
static const char s_credit_assistant_producer[20] = "Assistant Producer";
static const char s_credit_yuichi_ishibashi[20] = "Yuichi Ishibashi";
static const char s_credit_jyosuke_kaji[16] = "Jyosuke Kaji";
static const char s_credit_yoshinori_maru[16] = "Yoshinori Maru";
static const char s_credit_nobuhiro_kunishima[20] = "Nobuhiro Kunishima";
static const char s_credit_takuji_hotta[16] = "Takuji Hotta";
static const char s_credit_special_thanks[16] = "Special Thanks";
static const char s_credit_mario_club[12] = "MarioClub";
static const char s_credit_h_nakao[8] = "H.Nakao";
static const char s_credit_y_saegusa[12] = "Y.Saegusa";
static const char s_credit_t_ohno[8] = "T.Ohno";
static const char s_credit_k_kashiwara[12] = "K.Kashiwara";
static const char s_credit_s_saijyo[12] = "S.Saijyo";
static const char s_credit_m_moriguchi[12] = "M.Moriguchi";
static const char s_credit_n_seino[8] = "N.Seino";
static const char s_credit_m_saito[8] = "M.Saito";
static const char s_credit_h_tsuyama[12] = "H.Tsuyama";
static const char s_credit_k_yokota[12] = "K.Yokota";
static const char s_credit_n_arata[8] = "N.Arata";
static const char s_credit_t_tsuchiya[12] = "T.Tsuchiya";
static const char s_credit_y_sudo[8] = "Y.Sudo";
static const char s_credit_bug_check[12] = "Bug Check";
static const char s_credit_yayoi_kito[12] = "Yayoi Kito";
static const char s_credit_manual_edit[12] = "Manual Edit";
static const char s_credit_george_kurokawa[16] = "GEORGE Kurokawa";
static const char s_credit_title_logo_design[20] = "Title Logo Design";
static const char s_credit_toshiaki_kato[16] = "Toshiaki Kato";
static const char s_credit_character_illustration[24] = "Character Illustration";
static const char s_credit_hitoshi_sakimoto[20] = "Hitoshi Sakimoto";
static const char s_credit_hayato_matsuo[16] = "Hayato Matsuo";
static const char s_credit_masaharu_iwata[16] = "Masaharu Iwata";
static const char s_credit_music_composer[16] = "Music Composer";
static const char s_credit_toshiaki_imai[16] = "Toshiaki Imai";
static const char s_credit_sound_director[16] = "Sound Director";
static const char s_credit_kiyoshi_akimoto[16] = "Kiyoshi Akimoto";
static const char s_credit_hiroto_kondou[16] = "Hiroto Kondou";
static const char s_credit_kenichi_irie[16] = "Kenichi Irie";
static const char s_credit_assistant_designer[20] = "Assistant Designer";
static const char s_credit_masayuki_fujiki[16] = "Masayuki Fujiki";
static const char s_credit_naoki_katayose[16] = "Naoki Katayose";
static const char s_credit_yukiko_wada[12] = "Yukiko Wada";
static const char s_credit_effect_design[16] = "Effect Design";
static const char s_credit_yuki_mizoguchi[16] = "Yuki Mizoguchi";
static const char s_credit_chiho_kawase[16] = "Chiho Kawase";
static const char s_credit_teruhito_anbo[16] = "Teruhito Anbo";
static const char s_credit_bg_design[12] = "BG Design";
static const char s_credit_kazue_kondou[16] = "Kazue Kondou";
static const char s_credit_kouji_kameyama[16] = "Kouji Kameyama";
static const char s_credit_hiroshi_seki[16] = "Hiroshi Seki";
static const char s_credit_nobuhisa_enomoto[20] = "Nobuhisa Enomoto";
static const char s_credit_nozomu_nishiiri[16] = "Nozomu Nishiiri";
static const char s_credit_character_model[16] = "Character Model";
static const char s_credit_satomi_hongo[16] = "Satomi Hongo";
static const char s_credit_ikumi_hachirou[16] = "Ikumi Hachirou";
static const char s_credit_tomoyuki_kunugi[16] = "Tomoyuki Kunugi";
static const char s_credit_kazutaka_matsuda[20] = "Kazutaka Matsuda";
static const char s_credit_character_graphic[20] = "Character Graphic";
static const char s_credit_kouji_takino[16] = "Kouji Takino";
static const char s_credit_chief_designer[16] = "Chief Designer";
static const char s_credit_takayuki_ishii[16] = "Takayuki Ishii";
static const char s_credit_cg_technical_support[24] = "CG Technical Support";
static const char s_credit_motohiko_suzuki[16] = "Motohiko Suzuki";
static const char s_credit_syu_kamiyama[16] = "Syu Kamiyama";
static const char s_credit_assistant_programmer[24] = "Assistant Programmer";
static const char s_credit_shinichi_fujisawa[20] = "Shinichi Fujisawa";
static const char s_credit_saichi_mima[12] = "Saichi Mima";
static const char s_credit_effect_program[16] = "Effect Program";
static const char s_credit_yuichi_murasawa[16] = "Yuichi Murasawa";
static const char s_credit_fieldmap_program[20] = "Fieldmap Program";
static const char s_credit_katsumi_ohno[16] = "Katsumi Ohno";
static const char s_credit_event_program[16] = "Event Program";
static const char s_credit_katsuyuki_ito[16] = "Katsuyuki Ito";
static const char s_credit_battle_program[16] = "Battle Program";
static const char s_credit_nobuo_morioka[16] = "Nobuo Morioka";
static const char s_credit_worldmap_program[20] = "Worldmap Program";
static const char s_credit_masaaki_kitagawa[20] = "Masaaki Kitagawa";
static const char s_credit_system_program[16] = "System Program";
static const char s_credit_junichi_hokada[16] = "Junichi Hokada";
static const char s_credit_satoshi_uchida[16] = "Satoshi Uchida";
static const char s_credit_assistant[16] = "   Assistant";
static const char s_credit_mizue_tanaka[16] = "Mizue Tanaka";
static const char s_credit_event_make[12] = "Event Make";
static const char s_credit_tomokazu_momota[16] = "Tomokazu Momota";
static const char s_credit_planner[8] = "Planner";
static const char s_credit_kazuhiro_kataoka[20] = "Kazuhiro Kataoka";
static const char s_credit_assistant_director[20] = "Assistant Director";
static const char s_credit_tatsuya_azeyagi[16] = "Tatsuya Azeyagi";
static const char s_credit_development_staff[20] = "Development staff";
static const char s_credit_sayaka_fujita[16] = "Sayaka Fujita";
static const char s_credit_miharu_ishigaki[16] = "Miharu Ishigaki";
static const char s_credit_mayumi_sugawara[16] = "Mayumi Sugawara";
static const char s_credit_yuko_tanisako[16] = "Yuko Tanisako";
static const char s_credit_graphics_designer[20] = "Graphics Designer";
static const char s_credit_tsutomu_takano[16] = "Tsutomu Takano";
static const char s_credit_programmer[12] = "Programmer";
static const char s_credit_iki_yasumoto[16] = "Iki Yasumoto";
static const char s_credit_director[12] = "Director";
static const char s_credit_space[4] = " ";
static const char s_credit_dual_corporation[20] = "DUAL Corporation";
static const char s_credit_wally_olson[12] = "Wally Olson";
static const char s_credit_brian_uy[12] = "Brian Uy";
static const char s_credit_game_testers[16] = "Game Testers";
static const char s_credit_colin_totman[16] = "Colin Totman";
static const char s_credit_senior_localization_editor[28] = "Senior Localization Editor";
static const char s_credit_kayoko_dietsche[16] = "Kayoko Dietsche";
static const char s_credit_eric_frey[12] = "Eric Frey";
static const char s_credit_naomi_saito[12] = "Naomi Saito";
static const char s_credit_yasutaka_asakura[20] = "Yasutaka Asakura";
static const char s_credit_translators[12] = "Translators";
static const char s_credit_yu_namba[12] = "Yu Namba";
static const char s_credit_project_leader[16] = "Project Leader";
static const char s_credit_gail_salamanca[16] = "Gail Salamanca";
static const char s_credit_product_specialist[20] = "Product Specialist";
static const char s_credit_sonoko_saito[16] = "Sonoko Saito";
static const char s_credit_international_coordinator[28] = "International Coordinator";
static const char s_credit_glenn_wissner[16] = "Glenn Wissner";
static const char s_credit_product_manager[16] = "Product Manager";
static const char s_credit_john_yamamoto[16] = "John Yamamoto";
static const char s_credit_executive_producer[20] = "Executive Producer";
static const char s_credit_atlus_usa_inc[20] = "Atlus U.S.A., Inc.";
static const char s_credit_localization_staff[20] = "Localization Staff";
static const char s_credit_ogre_battle_3[16] = "Ogre Battle 3";

/* Save menu palette, setup lists and viewport. */
u16 D_801B8BF0[] = {
    0x0000, 0x43F5, 0x4BAB, 0x8389, 0x8BCF, 0x0000, 0x0000, 0x0000,
    0x0000, 0x95B9, 0x7CDD, 0x6C9B, 0x74DD, 0x0000, 0x0000, 0x0000,
    0x0000, 0xFFFF, 0xBE79, 0x75AD, 0x766F, 0x0000, 0x0000, 0x0000,
};
CombatDrawCommand D_801B8C20[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xE3001201, 0x00000000 },
    { 0xE200001C, 0x00504240 },
    { 0xE3001001, 0x00008000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B8C50[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFDF6FB },
    { 0xE200001C, 0x005041C8 },
    { 0xDF000000, 0x00000000 },
};
u8 D_801B8C78[] = { 0x08, 0x09, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00 };
CombatDrawCommand D_801B8C80[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200405 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE3001801, 0x000000C0 },
    { 0xE3000C00, 0x00080000 },
    { 0xE2001E01, 0x00000000 },
    { 0xE3001201, 0x00003000 },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xFA000000, 0x000000FF },
    { 0xDF000000, 0x00000000 },
};
s16 D_801B8CF0[] = { 640, 480, 511, 4, 640, 480, 511, 4 };

/* Each cue has a text pointer, a kind byte, and a delay in frames. */
static Descriptor15Cue D_801B8D00[] = {
    { s_credit_ogre_battle_3, 6, { 0 }, 0 },
    { s_credit_localization_staff, 1, { 0 }, 34 },
    { s_credit_atlus_usa_inc, 1, { 0 }, 34 },
    { s_credit_executive_producer, 1, { 0 }, 68 },
    { s_credit_john_yamamoto, 2, { 0 }, 17 },
    { s_credit_product_manager, 1, { 0 }, 68 },
    { s_credit_glenn_wissner, 2, { 0 }, 17 },
    { s_credit_international_coordinator, 1, { 0 }, 68 },
    { s_credit_sonoko_saito, 2, { 0 }, 17 },
    { s_credit_product_specialist, 1, { 0 }, 68 },
    { s_credit_gail_salamanca, 2, { 0 }, 17 },
    { s_credit_project_leader, 1, { 0 }, 68 },
    { s_credit_yu_namba, 2, { 0 }, 17 },
    { s_credit_translators, 1, { 0 }, 68 },
    { s_credit_yu_namba, 2, { 0 }, 17 },
    { s_credit_yasutaka_asakura, 2, { 0 }, 17 },
    { s_credit_naomi_saito, 2, { 0 }, 17 },
    { s_credit_eric_frey, 2, { 0 }, 17 },
    { s_credit_kayoko_dietsche, 2, { 0 }, 17 },
    { s_credit_senior_localization_editor, 1, { 0 }, 68 },
    { s_credit_colin_totman, 2, { 0 }, 17 },
    { s_credit_game_testers, 1, { 0 }, 68 },
    { s_credit_gail_salamanca, 2, { 0 }, 17 },
    { s_credit_yu_namba, 2, { 0 }, 17 },
    { s_credit_colin_totman, 2, { 0 }, 17 },
    { s_credit_brian_uy, 2, { 0 }, 17 },
    { s_credit_wally_olson, 2, { 0 }, 17 },
    { 0, 7, { 0 }, 229 },
    { s_credit_dual_corporation, 1, { 0 }, 0 },
    { s_credit_space, 2, { 0 }, 17 },
    { s_credit_director, 1, { 0 }, 17 },
    { s_credit_iki_yasumoto, 2, { 0 }, 17 },
    { s_credit_programmer, 1, { 0 }, 51 },
    { s_credit_tsutomu_takano, 2, { 0 }, 17 },
    { s_credit_graphics_designer, 1, { 0 }, 51 },
    { s_credit_yuko_tanisako, 2, { 0 }, 17 },
    { s_credit_mayumi_sugawara, 2, { 0 }, 17 },
    { s_credit_miharu_ishigaki, 2, { 0 }, 17 },
    { s_credit_sayaka_fujita, 2, { 0 }, 17 },
    { 0, 7, { 0 }, 229 },
    { s_credit_development_staff, 1, { 0 }, 0 },
    { s_credit_space, 2, { 0 }, 17 },
    { s_credit_director, 1, { 0 }, 34 },
    { s_credit_tatsuya_azeyagi, 2, { 0 }, 17 },
    { s_credit_assistant_director, 1, { 0 }, 119 },
    { s_credit_kazuhiro_kataoka, 2, { 0 }, 17 },
    { s_credit_planner, 1, { 0 }, 85 },
    { s_credit_tomokazu_momota, 2, { 0 }, 17 },
    { s_credit_event_make, 1, { 0 }, 51 },
    { s_credit_mizue_tanaka, 2, { 0 }, 17 },
    { s_credit_event_make, 1, { 0 }, 51 },
    { s_credit_assistant, 1, { 0 }, 13 },
    { s_credit_satoshi_uchida, 2, { 0 }, 17 },
    { s_credit_junichi_hokada, 2, { 0 }, 17 },
    { 0, 7, { 0 }, 229 },
    { s_credit_system_program, 1, { 0 }, 0 },
    { s_credit_masaaki_kitagawa, 2, { 0 }, 17 },
    { s_credit_worldmap_program, 1, { 0 }, 51 },
    { s_credit_nobuo_morioka, 2, { 0 }, 17 },
    { s_credit_battle_program, 1, { 0 }, 51 },
    { s_credit_katsuyuki_ito, 2, { 0 }, 17 },
    { s_credit_event_program, 1, { 0 }, 51 },
    { s_credit_katsumi_ohno, 2, { 0 }, 17 },
    { s_credit_fieldmap_program, 1, { 0 }, 51 },
    { s_credit_yuichi_murasawa, 2, { 0 }, 17 },
    { s_credit_effect_program, 1, { 0 }, 51 },
    { s_credit_saichi_mima, 2, { 0 }, 17 },
    { s_credit_shinichi_fujisawa, 2, { 0 }, 17 },
    { s_credit_assistant_programmer, 1, { 0 }, 59 },
    { s_credit_syu_kamiyama, 2, { 0 }, 17 },
    { s_credit_motohiko_suzuki, 2, { 0 }, 17 },
    { s_credit_cg_technical_support, 1, { 0 }, 119 },
    { s_credit_takayuki_ishii, 2, { 0 }, 17 },
    { s_credit_chief_designer, 1, { 0 }, 144 },
    { s_credit_kouji_takino, 2, { 0 }, 17 },
    { s_credit_character_graphic, 1, { 0 }, 119 },
    { s_credit_kazutaka_matsuda, 2, { 0 }, 17 },
    { s_credit_tomoyuki_kunugi, 2, { 0 }, 17 },
    { s_credit_character_graphic, 1, { 0 }, 59 },
    { s_credit_assistant, 1, { 0 }, 13 },
    { s_credit_ikumi_hachirou, 2, { 0 }, 17 },
    { s_credit_satomi_hongo, 2, { 0 }, 17 },
    { s_credit_character_model, 1, { 0 }, 68 },
    { s_credit_nozomu_nishiiri, 2, { 0 }, 17 },
    { s_credit_nobuhisa_enomoto, 2, { 0 }, 17 },
    { s_credit_hiroshi_seki, 2, { 0 }, 17 },
    { s_credit_kouji_kameyama, 2, { 0 }, 17 },
    { s_credit_character_model, 1, { 0 }, 85 },
    { s_credit_assistant, 1, { 0 }, 13 },
    { s_credit_kazue_kondou, 2, { 0 }, 17 },
    { s_credit_bg_design, 1, { 0 }, 51 },
    { s_credit_teruhito_anbo, 2, { 0 }, 17 },
    { s_credit_chiho_kawase, 2, { 0 }, 17 },
    { s_credit_bg_design, 1, { 0 }, 59 },
    { s_credit_assistant, 1, { 0 }, 13 },
    { s_credit_yuki_mizoguchi, 2, { 0 }, 17 },
    { s_credit_effect_design, 1, { 0 }, 51 },
    { s_credit_yukiko_wada, 2, { 0 }, 17 },
    { s_credit_naoki_katayose, 2, { 0 }, 17 },
    { s_credit_masayuki_fujiki, 2, { 0 }, 17 },
    { s_credit_assistant_designer, 1, { 0 }, 76 },
    { s_credit_kenichi_irie, 2, { 0 }, 17 },
    { s_credit_hiroto_kondou, 2, { 0 }, 17 },
    { s_credit_kiyoshi_akimoto, 2, { 0 }, 17 },
    { s_credit_sound_director, 1, { 0 }, 144 },
    { s_credit_toshiaki_imai, 2, { 0 }, 17 },
    { s_credit_music_composer, 1, { 0 }, 51 },
    { s_credit_masaharu_iwata, 2, { 0 }, 17 },
    { s_credit_hayato_matsuo, 2, { 0 }, 17 },
    { s_credit_hitoshi_sakimoto, 2, { 0 }, 17 },
    { s_credit_character_illustration, 1, { 0 }, 110 },
    { s_credit_toshiaki_kato, 2, { 0 }, 17 },
    { s_credit_title_logo_design, 1, { 0 }, 85 },
    { s_credit_george_kurokawa, 2, { 0 }, 17 },
    { s_credit_manual_edit, 1, { 0 }, 51 },
    { s_credit_yayoi_kito, 2, { 0 }, 17 },
    { s_credit_bug_check, 1, { 0 }, 102 },
    { s_credit_y_sudo, 2, { 0 }, 17 },
    { s_credit_t_tsuchiya, 2, { 0 }, 17 },
    { s_credit_n_arata, 2, { 0 }, 17 },
    { s_credit_k_yokota, 2, { 0 }, 17 },
    { s_credit_h_tsuyama, 2, { 0 }, 17 },
    { s_credit_m_saito, 2, { 0 }, 17 },
    { s_credit_n_seino, 2, { 0 }, 17 },
    { s_credit_m_moriguchi, 2, { 0 }, 17 },
    { s_credit_s_saijyo, 2, { 0 }, 17 },
    { s_credit_k_kashiwara, 2, { 0 }, 17 },
    { s_credit_t_ohno, 2, { 0 }, 17 },
    { s_credit_y_saegusa, 2, { 0 }, 17 },
    { s_credit_h_nakao, 2, { 0 }, 17 },
    { s_credit_mario_club, 5, { 0 }, 25 },
    { s_credit_special_thanks, 1, { 0 }, 93 },
    { s_credit_takuji_hotta, 2, { 0 }, 17 },
    { s_credit_nobuhiro_kunishima, 2, { 0 }, 17 },
    { s_credit_yoshinori_maru, 2, { 0 }, 17 },
    { s_credit_jyosuke_kaji, 2, { 0 }, 17 },
    { s_credit_yuichi_ishibashi, 2, { 0 }, 17 },
    { s_credit_assistant_producer, 1, { 0 }, 93 },
    { s_credit_takayuki_yasumitsu, 2, { 0 }, 17 },
    { s_credit_producer, 1, { 0 }, 85 },
    { s_credit_makoto_tokugawa, 2, { 0 }, 17 },
    { 0, 0, { 0 }, 0 },
    { s_credit_planning_and_development, 1, { 0 }, 0 },
    { 0, 3, { 0 }, 0 },
    { s_credit_presented, 1, { 0 }, 0 },
    { s_credit_by, 1, { 0 }, 0 },
    { 0, 4, { 0 }, 0 },
    { 0, 0, { 0 }, 0 },
};

/* The final four bytes include the terminator used by the glyph loop. */
u8 D_801B93F0[60] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz.3&,";


/* Signed glyph insets, slide durations and caption task state. */
s8 D_801B942C[][2] = {
    { 1, 4 }, { 1, 4 }, { 1, 5 }, { 1, 4 }, { 1, 4 },
    { 1, 4 }, { 1, 4 }, { 1, 4 }, { 4, 5 }, { 1, 5 },
    { 1, 4 }, { 1, 4 }, { 1, 3 }, { 1, 4 }, { 1, 4 },
    { 1, 4 }, { 1, 4 }, { 1, 4 }, { 1, 5 }, { 1, 4 },
    { 1, 4 }, { 1, 5 }, { 1, 5 }, { 1, 4 }, { 1, 5 },
    { 1, 4 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 2, 6 }, { 2, 6 }, { 2, 6 },
    { 2, 6 }, { 2, 6 }, { 3, 6 }, { 2, 6 }, { 2, 6 },
    { 4, 7 }, { 2, 6 }, { 2, 6 }, { 4, 7 }, { 2, 6 },
    { 2, 6 }, { 2, 6 }, { 2, 6 }, { 2, 6 }, { 2, 7 },
    { 2, 6 }, { 3, 6 }, { 2, 6 }, { 2, 7 }, { 2, 4 },
    { 2, 6 }, { 2, 6 }, { 2, 6 }, { 2, 8 }, { 1, 5 },
    { 1, 4 }, { 2, 8 },
};
u16 D_801B94A8[] = { 670, 1020, 905, 760, 730, 730, 700, 730 };
Descriptor15TaskScene *D_801B94B8 = 0;
void *D_801B94BC = 0;
CombatDrawCommand D_801B94C0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFC129A25, 0xFF37FFFF },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xDF000000, 0x00000000 },
};
s16 D_801B9508[12] = { 640, 480, 511, 4, 640, 480, 511, 4 };

/* Slide selectors and translations precede the camera parameters. */
s16 D_801B9520[] = { 62, 37, -32764, 53, 52, 57, -32754, 0 };
s16 D_801B9530[][2] = {
    { -20, 10 }, { 0, 0 }, { 45, 10 }, { 20, -50 }, { 0, -25 },
    { 50, -55 }, { 15, -30 },
};
float D_801B954C = 82.3889999f;
float D_801B9550 = 41.6349983f;
float D_801B9554 = 40.1220016f;
float D_801B9558 = -1.5f;
float D_801B955C = 0.0f;
float D_801B9560 = -1.26999998f;
float D_801B9564 = 0.100000001f;
float D_801B9568 = 12.8800001f;
float D_801B956C = 0.0f;
float D_801B9570 = 0.0f;
float D_801B9574 = 0.0f;

/* Slide display lists. The last list calls the preceding setup. */
CombatDrawCommand D_801B9578[] = {
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001801, 0x000000C0 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE2001E01, 0x00000001 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B95C8[] = {
    { 0xFC1197FF, 0xFFFFFE38 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B95D8[] = {
    { 0xFC2197FF, 0xFFFFFE38 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B95E8[] = {
    { 0xFC62FE03, 0x1F0CF3FD },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B95F8[] = {
    { 0xFC62FE03, 0x2F0D73FD },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B9608[] = {
    { 0xFC11A7FF, 0xFFFFFE38 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B9618[] = {
    { 0xFC1197FF, 0xFFFFFE38 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B9628[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00100000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xE200001C, 0x0C184240 },
    { 0xE3001801, 0x000000C0 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE2001E01, 0x00000001 },
    { 0xE3000F00, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B9698[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xE200001C, 0x0F0A4000 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xE3001801, 0x000000C0 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE2001E01, 0x00000001 },
    { 0xE3000F00, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B9710[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00100000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xE200001C, 0x0C184240 },
    { 0xFC11FFFF, 0xFFFFF438 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3000F00, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B9770[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xE3001001, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFC11FE23, 0xFFFFF7FB },
    { 0xE200001C, 0x00504240 },
    { 0xE2001E01, 0x00000001 },
    { 0xE3001201, 0x00002000 },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801B97D8[] = {
    { 0xDE000000, (u32)D_801B9770 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00100000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000F00, 0x00000000 },
    { 0xFC257FFF, 0x1FFCFA38 },
    { 0xDF000000, 0x00000000 },
};
static u32 s_slidePadding[2] = { 0 };

/* Campaign summary caption, counters and number spacing. */
s8 D_801B9820[][2] = {
    { 1, 4 }, { 1, 4 }, { 1, 5 }, { 1, 4 }, { 1, 5 },
    { 1, 4 }, { 1, 4 }, { 1, 4 }, { 4, 5 }, { 1, 5 },
    { 1, 4 }, { 1, 4 }, { 1, 3 }, { 1, 4 }, { 1, 4 },
    { 1, 4 }, { 1, 4 }, { 1, 4 }, { 1, 5 }, { 1, 4 },
    { 1, 4 }, { 1, 5 }, { 1, 5 }, { 1, 4 }, { 1, 5 },
    { 1, 4 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 2, 6 }, { 2, 6 }, { 2, 6 },
    { 2, 5 }, { 2, 6 }, { 3, 6 }, { 2, 6 }, { 2, 6 },
    { 4, 7 }, { 2, 6 }, { 2, 6 }, { 4, 6 }, { 2, 6 },
    { 2, 6 }, { 2, 6 }, { 2, 6 }, { 2, 6 }, { 2, 7 },
    { 2, 6 }, { 3, 6 }, { 2, 6 }, { 2, 7 }, { 2, 4 },
    { 2, 6 }, { 2, 6 }, { 2, 6 }, { 2, 9 }, { 1, 5 },
    { 1, 4 }, { 0, 0 },
};
u8 *D_801B989C = 0;
s16 D_801B98A0 = 0;
s32 D_801B98A4 = 0;
s16 D_801B98A8 = 0;
s32 D_801B98AC = 0;
u8 D_801B98B0[] = "The END";
CombatDrawCommand D_801B98B8[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFC129A25, 0xFF37FFFF },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xDF000000, 0x00000000 },
};
s16 D_801B9900 = 0;
s16 D_801B9902 = 0;
s16 D_801B9904 = 0;
s16 D_801B9906 = 0;
s16 D_801B9908 = 0;
s16 D_801B990A = 0;
u16 D_801B990C[] = { 16, 16, 15, 14, 16, 16, 15, 15, 15, 16 };
CombatDrawCommand D_801B9920[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFC129A25, 0xFF37FFFF },
    { 0xD7000002, (0x8000u << 16) | 0x8000u },
    { 0xDF000000, 0x00000000 },
};
u8 D_801B9968[] = {
    0x02, 0x80, 0x01, 0xE0, 0x01, 0xFF, 0x00, 0x04, 0x02, 0x80, 0x01, 0xE0,
    0x01, 0xFF, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
u8 D_801B9980[] = {
    0x00, 0x00, 0x04, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00,
    0x02, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x01, 0x02, 0x00, 0x00,
};
u8 D_801B9998[] = { 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
ResourceArchiveTemplate D_801B99A0 = { { 0 } };

extern const u16 D_80190CA0[][4];
extern u8 D_801BA568[][2];
extern s16 D_801BA560;
extern SoundChannel g_bgm_sound_channel;

void cutscene_slide_render_to_buffer(s32 index);
void cutscene_slide_prepare_arena(void);
void cutscene_slide_alloc_buffers(void);
void func_0004ef60(void);
void func_001E0B60(void);
void func_001E0FC8(void);
void *resource_load_decompressed(u32 key);
s32 func_00050620(u8 **cursor);
u8 *func_000507e8(s32 id);
void cutscene_slide_free_buffers(void);
void func_0004f1bc(void);
void cutscene_slide_restore_arena(void);
void cutscene_slide_draw(s32 index, s32 alpha);
void cutscene_slide_draw_blend(s32 previous, s32 index, s32 alpha, s32 blend);

/* === Record font === */

/*
 * Return a 112 byte glyph or null. Control values 1, 2 and 3 identify space, tab and
 * newline. Other unsupported bytes have control zero.
 */
static inline u8 *lookup_glyph(u8 *text, u8 *control) {
    Descriptor15TaskScene *scene;
    u8 codepoint;

    *control = 0;
    codepoint = *text;
    scene = D_801B94B8;
    /* The record order is uppercase, lowercase, then a single period at index 52. */
    if (codepoint >= 'A' && codepoint <= 'Z') {
        return scene->records + (codepoint - 'A') * 112;
    } else if (codepoint >= 'a' && codepoint <= 'z') {
        return scene->records + (codepoint - 'a' + 26) * 112;
    } else if (codepoint == '.') {
        return scene->records + 52 * 112;
    } else {
        if (codepoint == ' ') {
            *control = 1;
        } else if (codepoint == '\t') {
            /* KMC uses the loop weight to choose the tab and newline registers. */
            do {
                *control = 2;
            } while (0);
        } else if (codepoint == '\n') {
            *control = 3;
        }
        return 0;
    }
}

/* Read signed spacing and lower the letters q, g and p by one pixel. */
static inline void read_metric(s16 *advance, s16 *bearing, s16 *y_offset, u8 code) {
    s16 slot;

    *y_offset = 0;
    if (code >= 'A' && code <= 'Z') {
        slot = code - 'A';
    } else if (code >= 'a' && code <= 'z') {
        slot = code - 'a' + 26;
        if (code == 'q' || code == 'g' || code == 'p') {
            *y_offset = 1;
        }
    } else if (code == '.') {
        slot = 52;
    } else {
        return;
    }

    {
        const u8 *widths = (const u8 *)&D_801BA568;
        const u8 *offsets = widths + 1;
        s32 displacement = slot * 2;

        *advance = (s8)widths[displacement];
        *bearing = (s8)offsets[displacement];
    }
}

/* Convert a clipped top edge to a texture offset in units of 1/32 pixel. */
/* The two halfword arguments preserve the operand order in the branch delay slot. */
static inline u32 glyph_texture_offset(s16 base, s16 offset) {
    return (u32)-NONPOS((s16)((s16)(base + offset) * 4) * 8) & 0xFFFF;
}

/*
 * Draw a zero terminated kind 2 string at the supplied origin. Controls move the pen
 * horizontally and unsupported bytes consume no width.
 */
void cutscene_caption_draw_record_text(u8 *initial, s32 initial_x, s32 initial_y) {
    u8 *text = initial;
    u32 x;
    u32 y;
    u32 coordinate;
    s16 clip_y;
    u8 control;
    s16 advance;
    s16 bearing;
    s16 y_offset;

    advance = 0;
    bearing = 0;
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80190CA0);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    {
        CombatDrawCommand *p = g_display_list_cursor;
        g_display_list_cursor = p + 1;
        p[0].first = 0xE7000000;
        p[0].second = 0;
        p[1].first = 0xE200001C;
        p[1].second = 0x00504240;
        /* Publish both advances in order before the final setup words. */
        gTitleCardDisplayListCursor = p + 2;
        gTitleCardDisplayListCursor = p + 3;
        p[2].first = 0xE3001001;
        p[2].second = 0x8000;
    }

    /* Reuse this temporary for the next X so KMC keeps the incoming Y for clipping. */
    coordinate = initial_y;
    y = coordinate;
    x = initial_x;
    if (*text != 0) {
        clip_y = (s16)coordinate;
        do {
            u8 *glyph;
            u32 left;

            glyph = lookup_glyph(text, &control);
            read_metric(&advance, &bearing, &y_offset, *text++);
            /*
             * Space advances 13. Tab and newline set absolute X positions and leave Y
             * alone.
             */
            if (control == 1) {
                x += 13;
            } else if (control == 2) {
                x = 180;
            } else if (control == 3) {
                x = 60;
            } else if (glyph) {
                s32 x_bearing = (u16)bearing;

                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xFD500000, (u32)glyph);
                COMBAT_DRAW_PAIR(0xF5500000, 0x07010040);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                left = x + x_bearing;
                COMBAT_DRAW_PAIR(0xF3000000, 0x07037800);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5400200, 0x00010040);
                COMBAT_DRAW_PAIR(0xF2000000, 0x0003C034);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                {
                    /*
                     * The drawn rectangle spans 11 by 14 pixels within the 16 by 14
                     * record.
                     */
                    u32 right = QUARTER_COORD((left + 11) * 4) << 12;
                    u32 bottom = QUARTER_COORD(((y + (u16)y_offset) + 14) * 4);
                    u32 left_field = QUARTER_COORD(left * 4) << 12;
                    u32 top = QUARTER_COORD((y + (u16)y_offset) * 4);
                    COMBAT_DRAW_PAIR((0xE4000000 | right) | bottom, left_field | top);
                }
                /*
                 * Offset the texture origin when the left or top edge lies off screen.
                 */
                COMBAT_DRAW_PAIR(
                    0xE1000000,
                    (((s16)(left * 4) < 0) ? ((u32)(-NONPOS((s16)(left * 4) * 8)) << 16) : 0U) |
                        ((clip_y + y_offset) * 4 < 0 ? glyph_texture_offset((s16)y, y_offset) : 0U));
                COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                coordinate = x + (u16)advance;
                x = coordinate;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
        } while (*text);
    }
}

/* === Atlas text and image captions === */

/* Draw one 16 pixel square from a 16 column atlas after its 32 byte palette. */
void cutscene_caption_draw_atlas_glyph(s32 character, s32 x, s32 y)
{
    Descriptor15TaskScene *state = D_801B94B8;
    s32 index = character - 'A';
    s32 column = (index % 16) * 16;
    s32 row = (index / 16) * 16;
    {
        u8 *pixels;
        CombatDrawCommand *command = g_display_list_cursor;
        command->first = 0xFD08007F;
        pixels = state->fieldD0;
        g_display_list_cursor = command + 1;
        command->second = (u32)pixels + 32;
    }
    COMBAT_DRAW_PAIR(0xF5080200, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF4000000 | COMBAT_DRAW_FIELD(column * 2, 12, 12) | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                     0x07000000 | COMBAT_DRAW_FIELD((column + 16) * 2, 12, 12) | COMBAT_DRAW_FIELD((row + 16) * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5000200, 0x00080200);
    COMBAT_DRAW_PAIR(0xF2000000 | COMBAT_DRAW_FIELD(column * 4, 12, 12) | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                     COMBAT_DRAW_FIELD((column + 16) * 4, 12, 12) | COMBAT_DRAW_FIELD((row + 16) * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    DRAW_STRIP(x * 4, y * 4, (x + 16) * 4, (y + 16) * 4, column, row);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw kind 1 text. Each cell advances 16 pixels less its two signed insets. */
void cutscene_caption_draw_atlas_text(u8 *initial_text, s32 x, s32 y)
{
    u8 *text = initial_text;
    Descriptor15TaskScene *scene = D_801B94B8;
    u32 character;
    COMBAT_DRAW_PAIR(0xFD100000, (u32)scene->fieldD0);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    while (*text != 0) {
        character = *text++;
        /*
         * Codes 0x41 through 0x7B index directly. Four other codes map to cells 0x7B
         * through 0x7E. Unsupported bytes leave an eight pixel gap.
         */
        if ((u32)(character - 'A') >= 0x3B) {
            if (character == '3') character = 0x7C;
            else if (character == '&') character = 0x7D;
            else if (character == '.') character = 0x7B;
            else if (character == ',') character = 0x7E;
            else {
                x += 8;
                continue;
            }
        }
        x -= D_801B942C[character - 'A'][0];
        cutscene_caption_draw_atlas_glyph(character, x, y);
        x += 16 - D_801B942C[character - 'A'][1];
    }
}

/* Draw the slot for kind 3 through 6 at x, y without checking the index. */
void cutscene_caption_draw_image(s32 kind, s32 x, s32 y)
{
    struct Descriptor15TaskSlot *slot;
    SizeCE *image;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFC129A25, 0xFF37FFFF);
    slot = &D_801B94B8->slots[kind - 3];
    image = slot->data;
    /* The palette follows the eight byte header and the size 0 pixel data. */
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (campaign_image_pixel_bytes(0, image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    campaign_draw_image_region(image, 0, 0, image->w, image->h, x, y);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Visit visible slots in order, using the low alpha byte for each entry. Kind zero
 * draws nothing. Cue markers must be handled before this pass.
 */
void cutscene_caption_draw_active_entries(Descriptor15Task *task)
{
    Descriptor15Sequence *sequence = (Descriptor15Sequence *)((u8 *)task + 0x18);
    s16 index;
    if (task != 0) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B94C0);
        for (index = 0; index < 20; index++) {
            Descriptor15Caption *entry = &sequence->captions[index];
            if (entry->flags & 1) {
                COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | (u8)entry->alpha);
                if (entry->kind == 1) {
                    cutscene_caption_draw_atlas_text(entry->text, entry->x, entry->y);
                } else if (entry->kind == 2) {
                    cutscene_caption_draw_record_text(entry->text, entry->x, entry->y);
                } else if (entry->kind != 0) {
                    cutscene_caption_draw_image(entry->kind, entry->x, entry->y);
                }
            }
        }
    }
}

/* === Slide playback === */

/* Return a finished callback slot to the head of the pool. */
static inline void release_task_slot(Descriptor15Task *task)
{
    task->callback = 0;
    task->waiting = 0;
    task->next = D_801BA5D8;
    D_801BA5D8 = task - D_801BA6E4;
}

/*
 * Run the secondary callback for the supplied state and return zero. The first level
 * controls a single slide, the second blends adjacent slides. Clearing scene->secondary
 * on release signals completion.
 */
s32 cutscene_slide_fade_task(u16 state, Descriptor15Task *task)
{
    s32 event;
    Descriptor15TaskScene *scene;
    Descriptor15Interpolation *fade_control;
    Descriptor15Fade *fade = (Descriptor15Fade *)((u8 *)task + 0x18);

    event = state;
    scene = D_801B94B8;
    fade_control = &scene->interpolation;
    if (event == 0x100) {
        goto start_fade;
    }
    if (event < 0x101) {
        if (event == 0x10) {
            goto start_task;
        }
        if (event == 0x11) {
            goto release_task;
        }
    } else {
        if (event == 0x102) {
            goto finish_fade;
        }
        if (event < 0x102) {
            goto advance_fade;
        }
    }
    return 0;

release_task:
    release_task_slot(task);
    scene->secondary = 0;
    goto done;

start_task:
    fade->index = 0;
    fade->delay = 34;
    fade->first = 0;
    fade->second = 0;
    task->state = 0x100;
    goto done;

start_fade:
    /*
     * The 34th visit starts the rise. Integer division gives one unit per step to 155.
     */
    if ((fade->delay -= 1) <= 0) {
        fade->delay = 0;
        fade_control->value = &fade->first;
        fade_control->target = 155;
        fade_control->frames = 120;
        if (cutscene_caption_step_fade()) {
            u32 delay = D_801B94A8[fade->index];
            task->state = 0x101;
            fade->delay = delay;
        }
    }
    return 0;

advance_fade:
    /*
     * The dwell timer runs during blending. Each new index resets the blend and takes
     * its first step in this same call.
     */
    if ((fade->delay -= 1) <= 0) {
        fade->second = 0;
        /*
         * Only indices 0 through 6 are read. Hold the last image at full blend for the
         * exit fade.
         */
        if (++fade->index == 7) {
            fade->index = 6;
            fade->first = 155;
            fade->second = 255;
            task->state = 0x102;
            goto done;
        }
        fade->delay = D_801B94A8[fade->index];
    }
    fade_control->value = &fade->first;
    fade_control->target = 155;
    fade_control->frames = 120;
    cutscene_caption_step_fade();
    /*
     * A step of 2 needs 128 updates to reach 255. Shorter delays can cut a blend short.
     */
    fade_control->value = &fade->second;
    fade_control->target = 255;
    fade_control->frames = 120;
    cutscene_caption_step_fade();
    goto done;

finish_fade:
    /* Fade 155 to zero in steps of 2, then release on the next callback. */
    fade_control->value = &fade->first;
    fade_control->target = 0;
    fade_control->frames = 120;
    if (cutscene_caption_step_fade()) {
        task->state = 0x11;
    }

done:
    return 0;
}

/* === Caption placement and timing === */

/*
 * Copy the current cue into a transparent slot at the given position without consuming
 * it.
 */
static inline void set_caption(Descriptor15Caption *caption, Descriptor15Sequence *sequence, s32 x, s32 y)
{
    u8 *text = (u8 *)D_801B8D00[sequence->index].text;
    caption->x = x;
    caption->y = y;
    caption->alpha = 0;
    caption->text = text;
    caption->kind = D_801B8D00[sequence->index].kind;
}

/* Activate a specified slot, place the cue and advance the cursor by one row. */
static inline void start_caption(Descriptor15Sequence *sequence, s32 slot, s32 x, s32 y)
{
    Descriptor15Caption *caption = &sequence->captions[slot];
    caption->flags |= 1;
    set_caption(caption, sequence, x, y);
    sequence->index++;
}

/* Move a visible slot up one pixel and adjust opacity from its new Y coordinate. */
static inline void scroll_caption(Descriptor15Sequence *sequence, s32 index)
{
    Descriptor15Caption *caption = &sequence->captions[index];
    if (caption->flags & 1) {
        s32 alpha = caption->alpha;
        /*
         * Below 40, lose 7. From 40 through 219, gain 5. At 220 or above, keep the old
         * alpha.
         */
        if ((caption->y -= 1) < 40) {
            alpha -= 7;
            if (alpha < 0) {
                alpha = 0;
            }
        } else if (caption->y < 220) {
            alpha += 5;
            if (alpha > 255) {
                alpha = 255;
            }
        }
        caption->alpha = alpha;
        /* Reclaim the slot only after its origin has passed Y = -16. */
        if (caption->y < -16) {
            caption->flags ^= caption->flags;
        }
    }
}

/* Step caption alpha and report completion. A full fade takes 37 calls. */
static inline s16 fade_caption(Descriptor15Interpolation *control, Descriptor15Caption *caption, s16 target)
{
    control->target = target;
    control->frames = 34;
    control->value = &caption->alpha;
    return cutscene_caption_step_fade();
}

/* Suspend the callback for delay scans. The separate cue countdown stays intact. */
static inline void pause_sequence(Descriptor15Task *task, s16 delay, u16 next)
{
    task->delay = delay;
    task->resume_state = next;
    task->state = 0;
}

/*
 * Run the primary callback and return zero. A text pointer selects ordinary content in
 * state 0x103. A null pointer with kind 7 introduces a pair, and kind 0 starts the
 * closing sequence. Other null kinds leave the cursor in place.
 */
s32 cutscene_caption_sequence_task(u16 state, Descriptor15Task *task)
{
    Descriptor15TaskScene *scene = D_801B94B8;
    Descriptor15Interpolation *control = &scene->interpolation;
    Descriptor15Sequence *sequence = (Descriptor15Sequence *)((u8 *)task + 0x18);
    Descriptor15Caption *caption;
    Descriptor15Task *secondary;
    s16 index;
    u8 kind;

    switch (state) {
    case 0x11:
        resource_free(sequence->captions);
        release_task_slot(task);
        D_801B94B8->task = 0;
        break;
    case 0x10:
        sequence->captions = resource_alloc(20 * sizeof(Descriptor15Caption));
        sequence->index = 0;
        /*
         * D_801BA560 tracks the next slide to render independently of the displayed
         * index.
         */
        D_801BA560 = 4;
        for (index = 0; index < 20; index++) {
            caption = &sequence->captions[index];
            caption->flags ^= caption->flags;
        }
        task->state = 0x100;
        break;
    case 0x100:
        /*
         * Both starts advance the cursor. The second read leaves cue 2's delay intact
         * through the opening pauses.
         */
        start_caption(sequence, 18, 90, 100);
        sequence->delay = D_801B8D00[sequence->index].delay;
        start_caption(sequence, 19, 87, 125);
        sequence->delay = D_801B8D00[sequence->index].delay;
        pause_sequence(task, 60, 0x101);
        break;
    case 0x101:
        if (fade_caption(control, &sequence->captions[18], 255)) {
            /* Build the first four images once slot 18 reaches full opacity. */
            cutscene_slide_render_to_buffer(0);
            cutscene_slide_render_to_buffer(1);
            cutscene_slide_render_to_buffer(2);
            cutscene_slide_render_to_buffer(3);
            pause_sequence(task, 10, 0x102);
        }
        break;
    case 0x102:
        if (fade_caption(control, &sequence->captions[19], 255)) {
            /* Slide timing begins while the caption task pauses for another 80 scans. */
            secondary = start_task(cutscene_slide_fade_task);
            D_801B94B8->secondary = secondary;
            pause_sequence(task, 80, 0x103);
        }
        break;
    case 0x103:
        if ((sequence->delay -= 1) <= 0) {
            sequence->delay = 0;
            if (D_801B8D00[sequence->index].text != 0) {
                /*
                 * Choose the first unused slot. If all 20 are occupied, overwrite slot
                 * zero.
                 */
                for (index = 0; index < 20; index++) {
                    caption = &sequence->captions[index];
                    if (caption->flags == 0) {
                        break;
                    }
                    if (index == 19) {
                        caption = sequence->captions;
                    }
                }
                kind = D_801B8D00[sequence->index].kind;
                /*
                 * Only kinds 1, 2 and 5 set fresh fields here. Other kinds still
                 * consume the row and set the visibility bit.
                 */
                if (kind == 1) {
                    set_caption(caption, sequence, 75, 240);
                } else if (kind == 2) {
                    set_caption(caption, sequence, 95, 240);
                } else if (kind == 5) {
                    set_caption(caption, sequence, 63, 240);
                }
                caption->flags |= 1;
                sequence->index++;
                sequence->delay = D_801B8D00[sequence->index].delay;
            } else if (D_801B8D00[sequence->index].kind == 7) {
                /*
                 * Skip the marker. The first row's delay applies to both rows, which
                 * must be kinds 1 or 2 for placement here.
                 */
                sequence->index++;
                sequence->delay = D_801B8D00[sequence->index].delay;
                for (index = 18; index < 20; index++) {
                    caption = &sequence->captions[index];
                    kind = D_801B8D00[sequence->index].kind;
                    if (kind == 1) {
                        set_caption(caption, sequence, 75, 120);
                    } else if (kind == 2) {
                        set_caption(caption, sequence, 95, 140);
                    }
                    caption->flags |= 1;
                    sequence->index++;
                }
                task->state = 0x104;
            } else if (D_801B8D00[sequence->index].kind == 0) {
                /*
                 * Consume the kind 0 marker and allow 68 updates before testing the
                 * next block.
                 */
                sequence->index++;
                sequence->delay = 68;
                task->state = 0x105;
            }
        }
        /* This scroll includes new entries and both members of a newly placed pair. */
        for (index = 0; index < 20; index++) {
            scroll_caption(sequence, index);
        }
        break;
    case 0x104:
        /* Hold slots 18 and 19 in place while the earlier slots continue to scroll. */
        if ((sequence->delay -= 1) <= 0) {
            sequence->delay = 0;
            fade_caption(control, &sequence->captions[18], 255);
            /*
             * Only slot 19 gates the render. Resume cue processing with the delay still
             * zero.
             */
            if (fade_caption(control, &sequence->captions[19], 255)) {
                cutscene_slide_render_to_buffer(D_801BA560++);
                task->state = 0x103;
            }
        }
        for (index = 0; index < 18; index++) {
            scroll_caption(sequence, index);
        }
        break;
    case 0x105:
        if ((sequence->delay -= 1) <= 0) {
            sequence->delay = 0;
            if (D_801B8D00[sequence->index].text != 0) {
                /*
                 * Only the first pointer is checked. Supply five consecutive rows, then
                 * a null marker to avoid replacing all five on the next visit.
                 */
                start_caption(sequence, 10, 70, 240);
                start_caption(sequence, 11, 119, 280);
                caption = &sequence->captions[12];
                caption->flags |= 1;
                caption->text = (u8 *)D_801B8D00[sequence->index].text;
                caption->x = 117;
                caption->y = 430;
                caption->alpha = 0;
                caption->kind = D_801B8D00[sequence->index].kind;
                sequence->index++;
                start_caption(sequence, 13, 99, 450);
                start_caption(sequence, 14, 109, 470);
                sequence->delay = 0;
            } else if (sequence->captions[12].y < 90) {
                /*
                 * This test uses Y before scrolling. The transition makes one last
                 * move, then state 0x106 holds the positions until the 102 count delay
                 * expires.
                 */
                sequence->delay = 102;
                task->state = 0x106;
            }
        }
        for (index = 0; index < 20; index++) {
            scroll_caption(sequence, index);
        }
        break;
    case 0x106:
        if ((sequence->delay -= 1) <= 0) {
            sequence->delay = 0;
            /*
             * Positions now stay fixed. Any one of the last three completed fades
             * selects release.
             */
            for (index = 12; index < 15; index++) {
                caption = sequence->captions;
                caption += index;
                if (fade_caption(control, caption, 0)) {
                    task->state = 0x11;
                }
            }
        }
        break;
    }
    return 0;
}

/* === Scene lifetime and frame dispatch === */

/* Build the three slot free list, leaving its head at the incoming index. */
static inline void initialize_tasks(void)
{
    Descriptor15Task *task;
    s32 index;

    D_801BA5DA = 3;
    D_801B94BC = resource_alloc(3 * sizeof(Descriptor15Task));
    D_801BA6E4 = D_801B94BC;
    for (index = 0; index < D_801BA5DA; index++) {
        D_801BA6E4[index].callback = 0;
    }
    task = D_801BA6E4;
    for (index = 1; index < D_801BA5DA; index++) {
        task->next = index;
        task++;
    }
    task->next = 0xFFFF;
}

/* Prepare the scene, slide storage, atlas, record font and four caption images. */
void cutscene_caption_scene_init(void)
{
    s16 index;
    u8 **records;
    u8 *cursor;
    Descriptor15TaskScene *scene;

    cutscene_slide_prepare_arena();
    initialize_tasks();
    func_00003564(0, 1, 1, 0x200, 1, 0x800, 0x2000);
    D_801B94B8 = resource_alloc(sizeof(*D_801B94B8));
    bzero(D_801B94B8, sizeof(*D_801B94B8));
    cutscene_slide_alloc_buffers();
    func_0004ef60();
    {
        Descriptor15TaskScene *owner = D_801B94B8;
        void *texture = resource_load_decompressed(0x1DD375A);
        cursor = D_801B93F0;
        owner->fieldD0 = texture;
    }
    scene = D_801B94B8;
    /*
     * D_801B93F0 drives the loop to a zero byte. The allocation has room for 53 decoded
     * glyphs, each 14 rows of eight bytes.
     */
    scene->records = resource_alloc(53 * 0x70);
    records = &scene->records;
    for (index = 0; *cursor != 0; index++) {
        u8 *source = func_000507e8((s16)func_00050620(&cursor));
        if (source != 0) {
            /*
             * This project's bcopy takes the source first. Missing glyphs get blank
             * records.
             */
            bcopy(source, *records + index * 0x70, 0x70);
        } else {
            bzero(*records + index * 0x70, 0x70);
        }
    }
    func_001E0B60();
    func_001E0FC8();
}

/*
 * Release scene resources and restore the arena. The primary callback frees its own
 * caption array in state 0x11.
 */
void cutscene_caption_scene_cleanup(void)
{
    Descriptor15TaskScene *scene;
    s16 index;

    cutscene_slide_free_buffers();
    scene = D_801B94B8;
    if (scene->fieldD0 != 0) {
        resource_free(scene->fieldD0);
        scene->fieldD0 = 0;
    }
    scene = D_801B94B8;
    if (scene->records != 0) {
        resource_free(scene->records);
        scene->records = 0;
    }
    for (index = 0; index < 4; index++) {
        void **slot = &D_801B94B8->slots[index].data;
        if (*slot != 0) {
            resource_free(*slot);
            *slot = 0;
        }
    }
    func_0004f1bc();
    if (D_801B94BC != 0) {
        resource_free(D_801B94BC);
        D_801B94BC = 0;
    }
    resource_free(D_801B94B8);
    D_801B94B8 = 0;
    cutscene_slide_restore_arena();
}

/*
 * Request music ID 16 and start the primary task in state 2. Wait for both task
 * pointers to clear, pass through state 5 and return -1 in state 1. Other visits scan
 * the pool and return zero.
 */
s16 cutscene_caption_scene_update(void)
{
    Descriptor15Task *task;
    s32 index;

    switch (D_801B94B8->state) {
    case 1:
        return -1;
    case 0:
        D_801B94B8->task = 0;
        D_801B94B8->secondary = 0;
        D_801B94B8->state = 2;
        break;
    case 2:
        func_0003fb94(&g_bgm_sound_channel, 16);
        D_801B94B8->task = start_task(cutscene_caption_sequence_task);
        D_801B94B8->state = 4;
        break;
    case 4:
        if (D_801B94B8->task == 0 && D_801B94B8->secondary == 0) {
            D_801B94B8->state = 5;
        }
        break;
    case 5:
        D_801B94B8->state = 1;
        break;
    }
    /*
     * A new task in a later slot can run after its initial 0x10 call in this same
     * update.
     */
    task = D_801BA6E4;
    for (index = 0; index < D_801BA5DA; index++) {
        if (task->callback != 0) {
            if (task->state >= 0x10) {
                task->callback(task->state, task);
            } else if (task->state == 0 && task->delay != -1) {
                if ((task->delay -= 1) <= 0) {
                    task->state = task->resume_state;
                }
            }
        }
        task++;
    }
    return 0;
}

/* Draw the current slide or blend, update the frame counts and overlay captions. */
void func_001E32E0(Descriptor15Frame *frame)
{
    Descriptor15Task *secondary;
    D_801969B0 = frame->matrices + gCardMatrixCount;
    D_80197178 = frame->vertices + D_800E79E0;
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B9508);
    secondary = D_801B94B8->secondary;
    if (secondary != 0) {
        /*
         * Halfwords 0, 4 and 5 of Descriptor15Fade hold the index, single alpha and
         * blend.
         */
        s16 *fade = (s16 *)((u8 *)secondary + 0x18);
        if (fade[0] == 0) {
            cutscene_slide_draw(0, fade[4]);
        } else if (fade[5] < 255) {
            /*
             * Blending fixes alpha at 200. A single slide uses the first level, which
             * peaks at 155.
             */
            cutscene_slide_draw_blend(fade[0] - 1, fade[0], 200, fade[5]);
        } else {
            cutscene_slide_draw(fade[0], fade[4]);
        }
    }
    gCardMatrixCount += D_801969B0 - (frame->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (frame->vertices + D_800E79E0);
    cutscene_caption_draw_active_entries(D_801B94B8->task);
}
