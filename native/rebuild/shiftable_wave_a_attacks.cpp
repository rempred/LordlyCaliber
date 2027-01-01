#include "rebuild/shiftable_wave_a.h"
#include "engine/attack_data.h"
#include "engine/project.h"
#include "rebuild/compiler.h"
#include <QFile>

namespace lordly {
namespace {

void addAtkTransform(ShiftableComposer &composer, const QString &sourceId, const QString &unitPath,
                     const QString &symbol, QVector<ShiftableAnchoredEdit> edits) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.symbol = symbol;
    c.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
    c.kind = ShiftableSourceContribution::Kind::AnchoredTransform;
    c.transforms = std::move(edits);
    composer.add(std::move(c));
}

void addAtkAppendix(ShiftableComposer &composer, const QString &sourceId, const QString &unitPath,
                    const QByteArray &code) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
    c.kind = ShiftableSourceContribution::Kind::UnitAppendix;
    c.replacement = code;
    composer.add(std::move(c));
}

void addAtkBodyReplace(ShiftableComposer &composer, const QString &sourceId, const QString &unitPath,
                       const QString &symbol, const QByteArray &body) {
    ShiftableSourceContribution c;
    c.sourceId = sourceId;
    c.unitPath = unitPath;
    c.symbol = symbol;
    c.layer = ShiftableSourceContribution::Layer::BuiltinFeature;
    c.kind = ShiftableSourceContribution::Kind::BodyReplace;
    c.allowClobberLowerLayers = true;
    c.replacement = body;
    composer.add(std::move(c));
}

QByteArray readAtkFile(const QString &name) {
    QFile file(":/game/attacks/" + name);
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing Wave A attack C resource: " + name);
    return file.readAll();
}

// Extracts the "{ ... }" body of a named function from a bundled attack C resource.
QByteArray extractFunctionBody(const QByteArray &source, const QByteArray &signatureAnchor) {
    const qsizetype sigAt = source.indexOf(signatureAnchor);
    if (sigAt < 0)
        throw Error("Missing Wave A attack function anchor: " + QString::fromLatin1(signatureAnchor));
    const qsizetype openBrace = source.indexOf('{', sigAt);
    if (openBrace < 0)
        throw Error("Missing opening brace for " + QString::fromLatin1(signatureAnchor));
    int depth = 0;
    for (qsizetype i = openBrace; i < source.size(); ++i) {
        if (source[i] == '{')
            ++depth;
        else if (source[i] == '}') {
            --depth;
            if (depth == 0)
                return source.mid(openBrace, i - openBrace + 1);
        }
    }
    throw Error("Unterminated function body for " + QString::fromLatin1(signatureAnchor));
}

void replaceRequired(QByteArray &text, const QByteArray &from, const QByteArray &to, const char *tag) {
    if (!text.contains(from))
        throw Error(QString("Wave A attack adaptation anchor missing (%1)").arg(tag));
    text.replace(from, to);
}

// Shared compact struct definitions injected into Wave A attack TUs.
const char *kAttackSettingsDecl = R"(
typedef struct LcAttackChoice {
    u16 source, replacement;
} LcAttackChoice;
typedef struct LcAttackMap {
    u8 signature[8];
    u16 count;
    u8 reserved[6];
    LcAttackChoice choices[1];
} LcAttackMap;
typedef struct LcAttackSettings {
    u8 behavior, animation, pattern, side;
    u16 mask, percent;
    u8 status, condition, chance, after, basis, shared;
    u16 after_percent;
    u8 reserved[5], visual, strikes, scaling;
    void *effect;
    const LcAttackMap *map;
} LcAttackSettings;
typedef struct LcAttackRec {
    const char *name;
    u8 category, element, field_06[10];
} LcAttackRec;
extern const LcAttackSettings lc_attack_settings[];
extern const LcAttackRec lc_attack_records[];
)";

const char *kCaptionStateDecl = R"(
typedef struct LcCaptionDirectory {
    u8 signature[8];
    u32 version, count, reserved;
    void **images;
} LcCaptionDirectory;
typedef struct LcCaptionRomDir {
    u32 rom_base, rom_size, rom_crc;
    u8 slots[256];
    u32 pad;
} LcCaptionRomDir;
typedef struct LcCaptionSlot {
    void *node;
    u32 identity;
} LcCaptionSlot;
typedef struct LcCaptionState {
    u32 pending, active;
    LcCaptionSlot slots[2];
} LcCaptionState;
extern const LcCaptionDirectory lc_caption_data;
extern LcCaptionState lc_caption_state;
)";

const char *kEffectTypesDecl = R"(
typedef struct LcEffectFrame {
    u32 offset, packed;
    u16 hold, reserved;
    u32 size;
} LcEffectFrame;
typedef struct LcEffectArtwork {
    u32 key, reserved, offset, size;
    u8 metadata[32];
    s16 hue;
    u16 reserved32;
    u32 color;
    u8 padding[8];
} LcEffectArtwork;
typedef struct LcEffectViewport {
    s16 scale[4], translation[4];
} LcEffectViewport;
typedef struct LcEffectEdits {
    u16 color_mode;
    s16 hue;
    u32 color;
    u16 scale;
    s16 x, y;
    u16 count;
    u32 elapsed, running;
    u8 reserved[8];
    LcEffectViewport viewport, original;
    LcEffectArtwork artwork[1];
} LcEffectEdits;
typedef struct LcEffectHeader {
    u32 signature, version, size;
    union {
        struct {
            u32 visual, audio;
        } offsets;
        struct {
            u16 imported, donor, reserved, delay;
            union {
                struct {
                    u16 width, height;
                } image;
                struct {
                    u16 duration, start;
                } motion;
            } layout;
            s16 x, y;
            u16 frames_or_easing;
            u8 placement, format;
            union {
                LcEffectFrame frames[1];
                LcEffectEdits edits;
            } content;
        } visual;
    } data;
} LcEffectHeader;
typedef int (*LcDrawCallback)(void *);
typedef struct LcGraphicOwner {
    u32 id;
    int (*callback)(u32, void *);
} LcGraphicOwner;
typedef struct LcEffectState {
    u32 active_id, tasks[256];
    LcGraphicOwner graphics[256];
    u32 packets[256], screens[256];
    LcDrawCallback packet_draw[256];
    void (*screen_draw[256])(void *);
    u32 cache[256], bypass_audio;
} LcEffectState;
extern LcEffectState lc_effect_state;
)";

const char *kStrikeStateDecl = R"(
typedef struct LcStrikePlaybackView {
    void *stream;
    int enabled;
    u32 sharedImpactTargets;
    u8 sources[20], targets[20], flags[20];
    u8 count[20], next[20];
    u32 results[20][36];
    void *afterStream;
    u32 after[20];
    int afterCount;
} LcStrikePlaybackView;
typedef struct LcStrikeStateView {
    union {
        LcStrikePlaybackView playback;
        u8 reserved[4096];
    } state;
    u8 *lists[4];
    u32 next;
} LcStrikeStateView;
extern LcStrikeStateView lc_strike_state;
)";

const char *kAudioStateDecl = R"(
typedef struct LcEffectAudioRow {
    s16 anchor;
    u16 delay;
    s16 cue;
    u16 request;
    u32 offset;
    void *source;
} LcEffectAudioRow;
typedef struct LcEffectAudio {
    u32 signature, version, count;
    u8 reserved[20];
    LcEffectAudioRow rows[1];
} LcEffectAudio;
typedef struct LcDelayedCue {
    LcEffectAudioRow *row;
    int actor, context;
    u32 due;
} LcDelayedCue;
typedef struct LcPendingSound {
    void *source;
    u32 due, side, reserved;
} LcPendingSound;
typedef struct LcSoundSeed {
    u32 handle, seed;
} LcSoundSeed;
typedef struct LcAudioState {
    u32 clock, count, reserved[2];
    LcDelayedCue cues[256];
    u32 tick, pending, padding[2];
    LcPendingSound sounds[256];
    LcSoundSeed seeds[128];
} LcAudioState;
extern LcAudioState lc_audio_state;
)";

} // namespace

void composeWaveAAttacks(const Project &project, ShiftableComposer &composer,
                         ShiftableManifest &manifest, const BuiltinShiftableOptions &options) {
    if (!options.relocateAttacks)
        return;

    const auto tools = project.tools() ? *project.tools() : ToolSettings::load(project.rom());
    const auto &bf = tools.bugfixes();
    const bool bf119 = bf.isEnabled("battle_spell_task_and_roster_dedup_safety");
    const bool bf24 = bf.isEnabled("combined_magic_power_sort_and_pair_reduction");
    const bool bf26 = bf.isEnabled("combined_poison_stat_penalty");
    const bool bf29 = bf.isEnabled("cockatrice_petrify_and_melee_golem_transform");
    const bool bf214 = bf.isEnabled("critical_hit_damage_cap_and_digit_clamp");
    const bool bf217 = bf.isEnabled("evocation_target_reuse_and_soldier_charge_abort");
    const bool bf421 = bf.isEnabled("battle_visual_and_timing_polish");
    const bool bf53 = bf.isEnabled("pedra_and_single_heal_secondary_guards");

    manifest.waveAAttacks = true;

    // =========================================================================
    // A. slab:cold-boot-loader-00040e80 (attack_resolution_and_character_growth.c)
    //    Hooks #03 (attack_resolve_effective_category) & #50 (attack_get_effective_element)
    // =========================================================================
    {
        const QString unit = "src/engine/attack_resolution_and_character_growth.c";
        addAtkTransform(
            composer, "builtin:attacks:00040e80_wraps", unit, {},
            {{"#include \"game/equipment_data.h\"",
              QByteArray("#include \"game/equipment_data.h\"\n") + kAttackSettingsDecl + kCaptionStateDecl},
             {"u8 attack_get_effective_element(s32 attack_id, s32 slot0, s32 slot1, s32 slot2, u16 slot3)",
              "u8 attack_get_effective_element(s32 attack_id, s32 slot0, s32 slot1, s32 slot2, u16 slot3);\n"
              "static u8 lc_orig_attack_get_effective_element(s32 attack_id, s32 slot0, s32 slot1, s32 slot2, u16 slot3)"},
             {"u8 attack_resolve_effective_category(u8 *out_attack, s32 primary_class, s32 secondary_class, s32 attack,\n"
              "                                     u8 element_id, u16 slot0, u16 slot1, u16 slot2, u16 slot3)",
              "u8 attack_resolve_effective_category(u8 *out_attack, s32 primary_class, s32 secondary_class, s32 attack,\n"
              "                                     u8 element_id, u16 slot0, u16 slot1, u16 slot2, u16 slot3);\n"
              "static u8 lc_orig_attack_resolve_effective_category(u8 *out_attack, s32 primary_class, s32 secondary_class, s32 attack,\n"
              "                                     u8 element_id, u16 slot0, u16 slot1, u16 slot2, u16 slot3)"}});
        addAtkAppendix(
            composer, "builtin:attacks:00040e80_impl", unit, R"(
u8 attack_get_effective_element(s32 attack_id, s32 slot0, s32 slot1, s32 slot2, u16 slot3) {
    if (lc_caption_state.active)
        attack_id = (s32)lc_caption_state.active - 1;
    return lc_orig_attack_get_effective_element(attack_id, slot0, slot1, slot2, slot3);
}
static int lc_atk_template_choice_40e80(int action, int resolved) {
    const LcAttackMap *map;
    int i, count;
    if (action < 1 || action > 254)
        return resolved;
    map = lc_attack_settings[action].map;
    if (!map)
        return resolved;
    count = map->count;
    for (i = 0; i < count; i++)
        if (map->choices[i].source == resolved)
            return map->choices[i].replacement;
    return resolved;
}
u8 attack_resolve_effective_category(u8 *out_attack, s32 primary_class, s32 secondary_class, s32 attack,
                                     u8 element_id, u16 slot0, u16 slot1, u16 slot2, u16 slot3) {
    u8 resolved, result;
    int donor = lc_attack_settings[attack & 255].behavior;
    int is_tmpl = (donor >= 45 && donor <= 54) || donor == 145;
    int mapped;
    if ((attack < 159 || !is_tmpl) && !lc_attack_settings[attack & 255].map)
        return lc_orig_attack_resolve_effective_category(out_attack, primary_class, secondary_class,
                                                         attack, element_id, slot0, slot1, slot2, slot3);
    resolved = (u8)(attack >= 159 ? donor : attack);
    result = lc_orig_attack_resolve_effective_category(&resolved, primary_class, secondary_class,
                                                       resolved, element_id, slot0, slot1, slot2, slot3);
    mapped = lc_atk_template_choice_40e80(attack, resolved);
    if (mapped != resolved)
        result = lc_attack_records[mapped & 255].category;
    if (out_attack)
        *out_attack = (u8)(resolved == donor && mapped == resolved ? attack : mapped);
    return result;
}
)");
    }

    // =========================================================================
    // B. ovl_10: battle_art_tables.c (#00, #02, #39), battle_scene_state.c (#37, #47, #48, #49),
    //            battle_sound_channel_requests.c (#44)
    // =========================================================================
    {
        const QString unit = "src/overlays/descriptor_10/battle_art_tables.c";
        addAtkTransform(
            composer, "builtin:attacks:ovl10_art_wraps", unit, {},
            {{"#include \"game/character_record.h\"",
              QByteArray("#include \"game/character_record.h\"\n") + kAttackSettingsDecl},
             {"s32 battle_attack_id_to_effect_id(u8 code)",
              "s32 battle_attack_id_to_effect_id(u8 code);\n"
              "static s32 lc_orig_battle_attack_id_to_effect_id(u8 code)"},
             {"u8 battle_effect_id_to_attack_id(unsigned int code)",
              "u8 battle_effect_id_to_attack_id(unsigned int code);\n"
              "static u8 lc_orig_battle_effect_id_to_attack_id(unsigned int code)"},
             {"int battle_art_get_action_pose_selector(int sourceArt, int ownerContext, int actionId, int rawMode)",
              "int battle_art_get_action_pose_selector(int sourceArt, int ownerContext, int actionId, int rawMode);\n"
              "static int lc_orig_battle_art_get_action_pose_selector(int sourceArt, int ownerContext, int actionId, int rawMode)"}});
        addAtkAppendix(
            composer, "builtin:attacks:ovl10_art_impl", unit, R"(
s32 battle_attack_id_to_effect_id(u8 code) {
    if (code >= 159)
        code = lc_attack_settings[code].animation;
    return lc_orig_battle_attack_id_to_effect_id(code);
}
u8 battle_effect_id_to_attack_id(unsigned int code) {
    if ((u8)code >= 159 && (u8)code <= 254)
        return (u8)code;
    return lc_orig_battle_effect_id_to_attack_id(code);
}
int battle_art_get_action_pose_selector(int sourceArt, int ownerContext, int actionId, int rawMode) {
    int pose = lc_orig_battle_art_get_action_pose_selector(sourceArt, ownerContext, actionId, rawMode);
    if ((pose & 255) == 0x28 && actionId >= 159)
        pose = lc_orig_battle_art_get_action_pose_selector(sourceArt, ownerContext,
                                                           lc_attack_settings[actionId & 255].animation, rawMode);
    return pose;
}
)");
    }

    {
        const QString unit = "src/overlays/descriptor_10/battle_scene_state.c";
        QVector<ShiftableAnchoredEdit> tuEdits{
            {"#include \"common/types.h\"",
             QByteArray("#include \"common/types.h\"\n") + kCaptionStateDecl +
                 (options.attackVisualEdits
                      ? QByteArray("extern void lc_attack_edit_scene_wrap(void (*)(void));\n")
                      : QByteArray{})},
            {"void battle_show_attack_name_panel(void *text, s32 right)",
             "void battle_show_attack_name_panel(void *text, s32 right);\n"
             "static void lc_orig_battle_show_attack_name_panel(void *text, s32 right)"},
            {"u8 *battle_scene_get_cached_attack_label(u32 key)",
             "u8 *battle_scene_get_cached_attack_label(u32 key);\n"
             "static u8 *lc_orig_battle_scene_get_cached_attack_label(u32 key)"}};
        if (options.attackVisualEdits) {
            tuEdits.append(ShiftableAnchoredEdit{
                "void func_001F3790(void)",
                "void func_001F3790(void);\nstatic void lc_orig_func_001F3790(void)"});
        }
        addAtkTransform(composer, "builtin:attacks:ovl10_scene_wraps", unit, {}, std::move(tuEdits));

        addAtkTransform(
            composer, "builtin:attacks:ovl10_caption_draw", unit, "func_001F265C",
            {{"    Size1F *frame;",
              "    Size1F *frame;\n"
              "    u32 lc_prev_active = lc_caption_state.active;\n"
              "    lc_caption_state.active =\n"
              "        (void *)panel == lc_caption_state.slots[0].node ? lc_caption_state.slots[0].identity :\n"
              "        (void *)panel == lc_caption_state.slots[1].node ? lc_caption_state.slots[1].identity : 0;"},
             {"    for (attack = 1; attack < 159; attack++) {\n"
              "        if (strcmp_0002c9e0((const unsigned char *)g_attack_table[attack].name,\n"
              "                          (const unsigned char *)panel->content->rows[0]) == 0) break;\n"
              "    }\n"
              "    palette = attack < 159 ? attack_get_effective_element((u8)attack, 0, 0, 0, 0) : 8;",
              "    if (lc_caption_state.active >= 2 && lc_caption_state.active - 1 < 255) {\n"
              "        attack = (s32)(lc_caption_state.active - 1);\n"
              "    } else {\n"
              "        for (attack = 1; attack < 255; attack++) {\n"
              "            if (g_attack_table[attack].name &&\n"
              "                strcmp_0002c9e0((const unsigned char *)g_attack_table[attack].name,\n"
              "                                (const unsigned char *)panel->content->rows[0]) == 0) break;\n"
              "        }\n"
              "    }\n"
              "    palette = attack < 255 ? attack_get_effective_element((u8)attack, 0, 0, 0, 0) : 8;"},
             {"    func_001F913C((Size1F *)battle_scene_get_cached_attack_label(battle_get_attack_label_index(attack)), x, y + 1);",
              "    func_001F913C((Size1F *)battle_scene_get_cached_attack_label(battle_get_attack_label_index(attack)), x, y + 1);\n"
              "    lc_caption_state.active = lc_prev_active;"}});

        QByteArray sceneImpl = R"(
static int lc_cap_equal(const char *a, const char *b) {
    int i;
    for (i = 0; i < 129; i++) {
        if (a[i] != b[i]) return 0;
        if (!a[i]) return 1;
    }
    return 0;
}
static u32 lc_cap_identify(const char *name) {
    int i;
    u32 count = lc_caption_data.count;
    for (i = 1; i < (int)count; i++)
        if (lc_cap_equal(name, attack_get_name(i)))
            return (u32)(i + 1);
    return 0;
}
void battle_show_attack_name_panel(void *text, s32 right) {
    const char *name = (const char *)text;
    char bounded[64];
    int i;
    int slot = right ? 0 : 1;
    LcCaptionSlot *current = &lc_caption_state.slots[slot];
    LcCaptionSlot *other = &lc_caption_state.slots[!slot];
    u32 identity = lc_caption_state.pending ? lc_caption_state.pending : lc_cap_identify(name);
    for (i = 0; i < 63 && name[i]; ++i)
        bounded[i] = name[i];
    bounded[i] = 0;
    lc_orig_battle_show_attack_name_panel(bounded, right);
    current->node = ((void **)((u8 *)g_battle_scene_context->field_56C4 + (0x5748 - 0x56c4)))[slot];
    if (other->node == current->node)
        other->node = 0;
    current->identity = identity;
}
u8 *battle_scene_get_cached_attack_label(u32 key) {
    u32 id = lc_caption_state.active;
    if (id && id <= lc_caption_data.count && lc_caption_data.version >= 9) {
        const LcCaptionRomDir *dir = (const LcCaptionRomDir *)lc_caption_data.images;
        u32 slot = dir->slots[id - 1];
        if (slot) {
            extern void func_0002de50(u32, u8 *, u32);
            u32 customKey = 0x80000000U | (slot - 1U);
            Slot1F *cache = (Slot1F *)g_battle_scene_context + 16;
            Slot1F *empty = 0;
            u8 *output;
            int i;
            for (i = 0; i < 16; i++) {
                if (!cache[i].data) {
                    if (!empty) empty = &cache[i];
                } else if ((u32)cache[i].ttl == customKey) {
                    cache[i].id = 15;
                    return cache[i].data;
                }
            }
            if (!empty) return 0;
            output = resource_alloc(736);
            if (!output) return 0;
            func_0002de50(dir->rom_base + (slot - 1U) * 736, output, 736);
            empty->data = output;
            empty->ttl = customKey;
            empty->id = 15;
            return output;
        }
    } else if (id && id <= lc_caption_data.count && lc_caption_data.version >= 7) {
        void **table = lc_caption_data.images;
        if (table && table[id - 1])
            return (u8 *)table[id - 1];
    }
    return lc_orig_battle_scene_get_cached_attack_label(key);
}
)";
        if (options.attackVisualEdits) {
            sceneImpl += R"(
void func_001F3790(void) {
    lc_attack_edit_scene_wrap(lc_orig_func_001F3790);
}
)";
        }
        addAtkAppendix(composer, "builtin:attacks:ovl10_scene_impl", unit, sceneImpl);
    }

    if (options.attackCustomAudio) {
        const QString unit = "src/overlays/descriptor_10/battle_sound_channel_requests.c";
        addAtkTransform(
            composer, "builtin:attacks:ovl10_sound_req_wrap", unit, {},
            {{"#include \"game/sound_channel_services.h\"",
              QByteArray("#include \"game/sound_channel_services.h\"\n") + kAttackSettingsDecl + kEffectTypesDecl},
             {"void func_00208DC8(void *channel, int request)",
              "void func_00208DC8(void *channel, int request);\n"
              "static void lc_orig_func_00208DC8(void *channel, int request)"}});
        addAtkAppendix(
            composer, "builtin:attacks:ovl10_sound_req_impl", unit, R"(
void func_00208DC8(void *channel, int request) {
    u32 id = lc_effect_state.active_id;
    if (id >= 1 && id <= 254 && !lc_effect_state.bypass_audio) {
        const LcEffectHeader *p = (const LcEffectHeader *)lc_attack_settings[id].effect;
        if (p && p->signature == 0x4c434658U && p->version == 0x30303033U)
            return;
    }
    lc_orig_func_00208DC8(channel, request);
}
)");
    }

    // =========================================================================
    // C. ovl_11: #17 (travel short-path), #43 (custom audio sound hook), effect-targets (if !1.19)
    // =========================================================================
    {
        const QString unit = "src/overlays/descriptor_11/effect_special_attacks_sonic_boom_to_abyss.c";
        addAtkTransform(
            composer, "builtin:attacks:ovl11_travel_wrap", unit, {},
            {{"s32 func_00257124(u16 message, P05CoordinateState *state)",
              "s32 func_00257124(u16 message, P05CoordinateState *state);\n"
              "static s32 lc_orig_func_00257124(u16 message, P05CoordinateState *state)"}});
        addAtkAppendix(
            composer, "builtin:attacks:ovl11_travel_impl", unit, R"(
s32 func_00257124(u16 message, P05CoordinateState *state) {
    int short_path = (message == 4097 && *(const float *)((const u8 *)state + 40) < 78.0f);
    s32 result = lc_orig_func_00257124(message, state);
    if (short_path)
        func_00262C80();
    return result;
}
)");
    }

    if (options.attackCustomAudio) {
        const QString unit = "src/overlays/descriptor_11/effect_target_placement_and_object_factories.c";
        addAtkTransform(
            composer, "builtin:attacks:ovl11_sound_wrap", unit, {},
            {{"#include \"game/sound_channel.h\"",
              "#include \"game/sound_channel.h\"\nextern int lc_attack_edit_sound_try(s32, u8, s32);"},
             {"void func_0024E9BC(s32 argument, u8 index, s32 value)",
              "void func_0024E9BC(s32 argument, u8 index, s32 value);\n"
              "static void lc_orig_func_0024E9BC(s32 argument, u8 index, s32 value)"}});
        addAtkAppendix(
            composer, "builtin:attacks:ovl11_sound_impl", unit, R"(
void func_0024E9BC(s32 argument, u8 index, s32 value) {
    if (lc_attack_edit_sound_try(argument, index, value))
        return;
    lc_orig_func_0024E9BC(argument, index, value);
}
)");
    }

    if (!bf119) {
        addAtkTransform(
            composer, "builtin:attacks:ovl11_effect_targets_flame",
            "src/overlays/descriptor_11/effect_flame_earth_healing_and_bane_spells.c", "func_00250C24",
            {{"                for (index = 1; state->pointer[index] != (u8)value; index++) {\n"
              "                }\n"
              "                func_0025CAF0(state->pointer[index], 0xA, 0);",
              "                for (index = 1; index < 9 && state->pointer[index] != 0xFF && state->pointer[index] != (u8)value; index++) {\n"
              "                }\n"
              "                if (index < 9 && state->pointer[index] != 0xFF) {\n"
              "                    func_0025CAF0(state->pointer[index], 0xA, 0);\n"
              "                }",
              true}});
        addAtkTransform(
            composer, "builtin:attacks:ovl11_effect_targets_ion",
            "src/overlays/descriptor_11/effect_ionosphere_plasma_ball_and_lava_spells.c", "func_00253D18",
            {{"                for (index = 1; state->value_04[index] != (u8)value; index++) {\n"
              "                }\n"
              "                func_0024DA10(state->value_04[index], p01_data_80209B50);\n"
              "                func_0025CAF0(state->value_04[index], 8, 2);",
              "                for (index = 1; index < 9 && state->value_04[index] != 0xFF && state->value_04[index] != (u8)value; index++) {\n"
              "                }\n"
              "                if (index < 9 && state->value_04[index] != 0xFF) {\n"
              "                    func_0024DA10(state->value_04[index], p01_data_80209B50);\n"
              "                    func_0025CAF0(state->value_04[index], 8, 2);\n"
              "                }"}});
    }

    // =========================================================================
    // D. ovl_12: #15, #16, #18, #19, #42 (always); #20, #21, #38, #45, #46 (edits/audio);
    //            #22..#36 (edits)
    // =========================================================================
    {
        const QString unit = "src/overlays/descriptor_12/effect_vector_and_matrix_math.c";
        addAtkTransform(
            composer, "builtin:attacks:ovl12_vec_wraps", unit, {},
            {{"void func_0025EFC8(void *vector)",
              "void func_0025EFC8(void *vector);\nstatic void lc_orig_func_0025EFC8(void *vector)"},
             {"float func_0025EF78(void *vectorView)",
              "float func_0025EF78(void *vectorView);\nstatic float lc_orig_func_0025EF78(void *vectorView)"}});
        addAtkAppendix(
            composer, "builtin:attacks:ovl12_vec_impl", unit, R"(
void func_0025EFC8(void *vector) {
    float *v = (float *)vector;
    if (v[0] == 0.0f && v[1] == 0.0f && v[2] == 0.0f) {
        v[0] = 1.0f;
        return;
    }
    lc_orig_func_0025EFC8(vector);
}
float func_0025EF78(void *vectorView) {
    float len = lc_orig_func_0025EF78(vectorView);
    return len == 0.0f ? 1.0f : len;
}
)");
    }

    {
        const QString unit = "src/overlays/descriptor_12/effect_blast_attacks_and_sonic_blade.c";
        addAtkTransform(
            composer, "builtin:attacks:ovl12_proj_wrap", unit, {},
            {{"s32 func_00273180(u16 message, P07State73180 *state)",
              "s32 func_00273180(u16 message, P07State73180 *state);\n"
              "static s32 lc_orig_func_00273180(u16 message, P07State73180 *state)"}});
        addAtkAppendix(
            composer, "builtin:attacks:ovl12_proj_impl", unit, R"(
s32 func_00273180(u16 message, P07State73180 *state) {
    s32 result = lc_orig_func_00273180(message, state);
    if (message == 4096 && *(const float *)((const u8 *)state + 40) <= *(const float *)((const u8 *)state + 48))
        func_0026285C(p07_context_80220FE8->value_14, 4099);
    return result;
}
)");
    }

    {
        const QString unit = "src/overlays/descriptor_12/effect_spell_side_fades_and_target_dispatch.c";
        addAtkTransform(
            composer, "builtin:attacks:ovl12_strikes_decl", unit, {},
            {{"#include \"game/effect_callbacks_p02.h\"",
              QByteArray("#include \"game/effect_callbacks_p02.h\"\n") + kStrikeStateDecl +
                  "static int lc_is_strike_list(u8 *targets) {\n"
                  "    int i;\n"
                  "    for (i = 0; i < 4; i++)\n"
                  "        if (lc_strike_state.lists[i] == targets) return 1;\n"
                  "    return 0;\n"
                  "}\n"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_strikes_driver", unit, "func_0026F578",
            {{"    case 0x1000:\n"
              "        value = state->value_00.value_04[state->value_10];",
              "    case 0x1000:\n"
              "        if (lc_is_strike_list(state->value_00.value_04)) {\n"
              "            for (i = 0; i < 8; i++)\n"
              "                if (state->value_1C[i].value_04) {\n"
              "                    func_00262830(0x1001);\n"
              "                    return 0;\n"
              "                }\n"
              "        }\n"
              "        value = state->value_00.value_04[state->value_10];"},
             {"            slot->value_04 = state->value_00.value_08(\n"
              "                state->value_00.value_00, state->value_00.value_02,\n"
              "                value, state->value_0C++);",
              "            slot->value_04 = state->value_00.value_08(\n"
              "                state->value_00.value_00, state->value_00.value_02,\n"
              "                value, lc_is_strike_list(state->value_00.value_04) ? state->value_0C++ % 6 : state->value_0C++);"},
             {"                if (!(slot->value_00 & 1)) {\n"
              "                    if (func_0026285C(slot->value_04, 0x1000)) {",
              "                if (!(slot->value_00 & 1)) {\n"
              "                    if (!lc_is_strike_list(state->value_00.value_04) && func_0026285C(slot->value_04, 0x1000)) {"},
             {"                if (func_0026285C(slot->value_04, 0x1001)) {\n"
              "                    func_0026285C(slot->value_04, 0x101);\n"
              "                    bzero(slot, 8);\n"
              "                }",
              "                if (func_0026285C(slot->value_04, 0x1001)) {\n"
              "                    func_0026285C(slot->value_04, 0x101);\n"
              "                    bzero(slot, 8);\n"
              "                    if (lc_is_strike_list(state->value_00.value_04)) {\n"
              "                        state->value_18 = 1;\n"
              "                        func_00262830(0x1000);\n"
              "                    }\n"
              "                }"}});
    }

    // #15 func_00263400 (effect_dispatch_and_scene_color.c)
    {
        const QString unit = "src/overlays/descriptor_12/effect_dispatch_and_scene_color.c";
        const bool needStateHooks = options.attackVisualEdits || options.attackCustomAudio;
        addAtkTransform(
            composer, "builtin:attacks:ovl12_dispatch_decls", unit, {},
            {{"#include \"game/effect_callbacks_p02.h\"",
              "#include \"game/effect_callbacks_p02.h\"\n"
              "typedef struct LcE03Task LcE03Task;\n"
              "typedef s32 (*LcE03TaskCallback)(u32, void *);\n"
              "struct LcE03Task { u16 next_free_00, unknown_02; LcE03TaskCallback callback_04; u16 state_08, unknown_0A; void *p0C, *p10, *field_14; u16 r18; s16 c1A; void *p1C; s32 f20; u8 payload_24[0x78]; };\n"
              "typedef struct LcE03RenderRecord LcE03RenderRecord;\n"
              "typedef void (*LcE03RenderCallback)(LcE03RenderRecord *);\n"
              "struct LcE03RenderRecord { u16 next_free_00, unknown_02; LcE03RenderCallback callback_04; float field_08; s32 field_0C; u16 field_10, unknown_12; u8 unknown_14[0x64]; };\n"
              "extern u16 D_80220DA0;\n"
              "extern LcE03RenderRecord *D_80220DA8;\n"
              "extern LcE03Task *D_80220FE8;\n"
              "extern void *g_battle_command_stream;\n"
              "extern u8 *g_battle_scene_context;\n"
              "extern void func_00262B68(void);\n"
              "static void *lc_visual_override_cb;\n"},
             {"extern u8 D_80220DB8[];",
              "extern u8 D_80220DB8[];\n"
              "ResultRecord lc_effect_ring[16];\n"
              "static s32 lc_last_ring_slot;"},
             {"void func_00263400(s16 code, u8 *first, u8 *second, u8 *third)",
              "void func_00263400(s16 code, u8 *first, u8 *second, u8 *third);\n"
              "static void lc_orig_func_00263400(s16 code, u8 *first, u8 *second, u8 *third)"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_ring_init", unit, "func_00263190",
            {{"    bzero(D_80220DB8, 0x50);",
              "    bzero(D_80220DB8, 0x50);\n"
              "    bzero(lc_effect_ring, sizeof(lc_effect_ring));\n"
              "    lc_last_ring_slot = -1;"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_ring_tick", unit, "func_002631CC",
            {{"    ResultRecord *record = (ResultRecord *)D_80220DB8;\n"
              "    s32 slot = 0;\n"
              "    s32 i;\n\n"
              "    for (; slot < 4; slot++, record++) {",
              "    ResultRecord *record = lc_effect_ring;\n"
              "    s32 slot = 0;\n"
              "    s32 i;\n\n"
              "    for (; slot < 16; slot++, record++) {"},
             {"                    record->state = 0;",
              "                    if (record == D_80220E08) {\n"
              "                        D_80220E08 = 0;\n"
              "                    }\n"
              "                    record->state = 0;"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_dispatch_cb", unit, "func_00263400",
            {{"    s32 slot = D_80220DB0;\n"
              "    s16 previousCode = 0;\n"
              "    ResultRecord *record = (ResultRecord *)D_80220DB8 + slot;",
              "    s32 slot = D_80220DB0 & 15;\n"
              "    s16 previousCode = 0;\n"
              "    ResultRecord *record = 0;"},
             {"    D_80220DB0 = slot + 1;\n"
              "    if (D_80220DB0 >= 4) {\n"
              "        D_80220DB0 = 0;\n"
              "    }\n"
              "    if (record->state != 0) {\n"
              "        for (;;) {\n"
              "        }\n"
              "    }",
              "    for (i = 0; i < 16; i++) {\n"
              "        s32 cand = (slot + i) & 15;\n"
              "        if (lc_effect_ring[cand].state == 0) {\n"
              "            slot = cand;\n"
              "            record = &lc_effect_ring[cand];\n"
              "            break;\n"
              "        }\n"
              "    }\n"
              "    if (record == 0) {\n"
              "        lc_last_ring_slot = -1;\n"
              "        battle_call_callback_f3(first[0]);\n"
              "        return;\n"
              "    }\n"
              "    D_80220DB0 = (slot + 1) & 15;\n"
              "    lc_last_ring_slot = slot;"},
             {"    result = func_00262910((void *)*entry, 0);\n"
              "    entryValue = (s32)*entry;",
              "    {\n"
              "        void *lc_cb = lc_visual_override_cb ? lc_visual_override_cb : (void *)*entry;\n"
              "        result = func_00262910(lc_cb, 0);\n"
              "        if (result == 0) {\n"
              "            record->state = 0;\n"
              "            lc_last_ring_slot = -1;\n"
              "            battle_call_callback_f3(first[0]);\n"
              "            return;\n"
              "        }\n"
              "        entryValue = (s32)lc_cb;\n"
              "    }"},
             {"    D_80220E08 = 0;\n"
              "    i = D_80220DB0 - 1;\n"
              "    if (i != D_80220DB0) {\n"
              "        s32 stop = D_80220DB0;\n"
              "        ResultRecord *base = (ResultRecord *)D_80220DB8;\n"
              "        walk = base + i;\n"
              "        do {\n"
              "            if (walk->state != 0 && (walk->flags & 1)) {\n"
              "                D_80220E08 = walk;\n"
              "                return;\n"
              "            }\n"
              "            i--;\n"
              "            walk--;\n"
              "            if (i < 0) {\n"
              "                walk = base + 3;\n"
              "                i = 3;\n"
              "            }\n"
              "        } while (i != stop);\n"
              "    }",
              "    D_80220E08 = 0;\n"
              "    for (i = 0; i < 16; i++) {\n"
              "        walk = &lc_effect_ring[(slot + 16 - i) & 15];\n"
              "        if (walk->state != 0 && (walk->flags & 1)) {\n"
              "            D_80220E08 = walk;\n"
              "            return;\n"
              "        }\n"
              "    }"}});

        QByteArray visualCode;
        visualCode += kAttackSettingsDecl;
        visualCode += kEffectTypesDecl;
        visualCode += kStrikeStateDecl;
        visualCode += R"(
typedef struct LcVisualScratch {
    u8 context_pad[64];
    LcEffectHeader *config;
    u8 *source, *targets, *extra;
    u32 repeat, donor;
} LcVisualScratch;
extern LcVisualScratch lc_attack_scratch;
extern void *resource_alloc(u32);
extern void *resource_free(void *);
extern void func_00262830(s16);
extern void battle_call_callback_f4(int, int);
extern float D_80220E20[], D_80220E90[];
extern u8 D_800E9C12;
)";
        if (options.attackCustomVisuals) {
            visualCode += readAtkFile("effect-image-draw.c") + "\n";
        }
        if (needStateHooks) {
            visualCode +=
                "extern void lc_effect_bind_current(void *);\n"
                "extern void lc_effect_start(void *);\n"
                "extern int lc_effect_push(void *);\n"
                "extern void lc_effect_pop(int);\n";
        } else {
            visualCode +=
                "static void lc_effect_bind_current(void *p) { (void)p; }\n"
                "static void lc_effect_start(void *p) { (void)p; }\n"
                "static int lc_effect_push(void *p) { (void)p; return 0; }\n"
                "static void lc_effect_pop(int old) { (void)old; }\n";
        }
        if (options.attackCustomAudio) {
            visualCode +=
                "extern void lc_audio_start(LcEffectHeader *, int);\n"
                "static LcEffectHeader *lc_vis_audio_base(LcEffectHeader *p) {\n"
                "    return (p && p->signature == 0x4c434658U && p->version == 0x30303033U)\n"
                "        ? (LcEffectHeader *)((u8 *)p + p->data.offsets.visual) : p;\n"
                "}\n";
        } else {
            visualCode +=
                "static void lc_audio_start(LcEffectHeader *p, int a) { (void)p; (void)a; }\n"
                "static LcEffectHeader *lc_vis_audio_base(LcEffectHeader *p) { return p; }\n";
        }
        visualCode += R"(
static void lc_vis_record_list(u8 *targets) {
    u32 at = lc_strike_state.next & 3U;
    lc_strike_state.lists[at] = targets;
    lc_strike_state.next = at + 1U;
}
static void lc_vis_share_first_impact(const u8 *targets, u32 mask) {
    int i;
    LcStrikePlaybackView *play = &lc_strike_state.state.playback;
    if (!mask || !play->enabled || play->stream != (void *)g_battle_command_stream || targets[1] == 255)
        return;
    for (i = 0; i <= 18 && targets[i] == play->targets[i]; i++)
        if (targets[i] == 255) {
            play->sharedImpactTargets = mask;
            return;
        }
}
typedef void (*LcVisualCallback)(int, void *);
typedef struct LcVisualState {
    LcEffectHeader *config;
    u8 *source, *targets, *extra;
    u8 *pixels;
    LcE03RenderRecord *drawing;
    u32 *commands;
    int frame, hold, delay, strike, donor;
} LcVisualState;
static int lc_native_without_contact(int effect) {
    return effect >= 93 && effect <= 96;
}
static void lc_frame_impacts(const u8 *targets, int strike) {
    int i;
    for (i = 0; i < (strike ? 1 : 20) && targets[i] != 255; i++) {
        if (targets[i] < 20)
            battle_call_callback_f4(targets[i], 10);
    }
}
typedef struct LcProjectileCueState {
    u8 native[4];
    const u8 *targets;
    int strike;
} LcProjectileCueState;
static void lc_projectile_cue(int state, void *data) {
    LcProjectileCueState *cue = (LcProjectileCueState *)data;
    if (state == 0x1001)
        lc_frame_impacts(cue->targets, cue->strike);
    func_00279810(state, data);
}
)";
        if (options.attackCustomVisuals) {
            visualCode += R"(
typedef struct LcVisualDrawing {
    u8 *pixels;
    LcEffectHeader *config;
    u8 *source, *targets;
    u32 *commands;
} LcVisualDrawing;
static void lc_visual_draw(LcE03RenderRecord *record) {
    LcVisualDrawing *node = (LcVisualDrawing *)record->unknown_14;
    int words, i, count, used = 0, origins[40];
    float positions[60];
    u32 occupied = 0, opponents = 0;
    u8 *actor;
    LcEffectHeader *config = node->config;
    u32 *list = (u32 *)g_display_list_cursor;
    u32 *commands = node->commands;
    const int placement = config->data.visual.placement;
    if (placement)
        for (i = 0; i < 20; ++i) {
            actor = g_battle_scene_context + 0x1C4 + i * 0xF8;
            if (!*(s32 *)(actor + 0x48))
                continue;
            occupied |= 1U << i;
            if (*(u32 *)(actor + 0x40) & 0x100U)
                opponents |= 1U << i;
            func_0024BF04(i, positions + i * 3, 0x10);
        }
    count = lc_visual_origins(placement, node->source, node->targets, positions, occupied,
                              opponents, D_80220E20, D_80220E90, origins);
    for (i = 0; i < count; ++i) {
        words = lc_visual_image_commands_format(
            commands + used, (u32)(node->pixels + 8), config->data.visual.layout.image.width,
            config->data.visual.layout.image.height, config->data.visual.x + 160 - origins[i * 2],
            config->data.visual.y + 120 - origins[i * 2 + 1], 2048,
            config->data.visual.format == 3);
        if (words > 0)
            used += words;
    }
    commands[used++] = 0xdf000000U;
    commands[used] = 0;
    list[0] = 0xde000000U;
    list[1] = (u32)commands;
    g_display_list_cursor = (void *)(list + 2);
}
static int lc_vis_unpack(const u8 *in, int length, u8 *out, int size) {
    int at = 0, used = 0, b, n, d, j, value;
    while (used < size && at < length) {
        b = in[at++]; d = 0; n = 0; value = 0;
        if (b >= 128) {
            if (at >= length) return 0;
            d = ((b & 7) * 256 + in[at++]) + 1;
            n = ((b >> 3) & 15) + 3;
        } else if (b >= 64) {
            n = (b & 63) + 1;
            if (at + n > length || used + n > size) return 0;
            for (j = 0; j < n; j++) out[used++] = in[at++];
            continue;
        } else if (b >= 32) {
            n = (b & 31) + 2;
        } else if (b >= 16) {
            if (at + 2 > length) return 0;
            j = in[at++];
            n = (b & 15) + ((j & 192) >> 2) + 4;
            d = ((j & 63) * 256 + in[at++]) + 1;
        } else if (b == 0) {
            if (at + 3 > length) return 0;
            n = in[at++] + 5;
            d = in[at++] * 256;
            d += in[at++] + 1;
        } else if (b == 1 || b == 2) {
            if (at >= length) return 0;
            n = in[at++] + 3;
            value = b == 1 ? 255 : 0;
        }
        if (n > size - used) return 0;
        for (j = 0; j < n; j++) {
            out[used] = (u8)(d ? (used >= d ? out[used - d] : 0) : value);
            used++;
        }
    }
    return used == size;
}
static int lc_vis_load_frame(LcVisualState *s) {
    LcEffectFrame *row = &s->config->data.visual.content.frames[s->frame];
    if (!lc_vis_unpack((u8 *)s->config + row->offset, (int)row->packed, s->pixels, (int)row->size))
        return 0;
    s->hold = row->hold;
    return s->hold > 0;
}
)";
        }
        visualCode += R"(
static void lc_vis_finish(LcVisualState *s) {
    u32 idx;
    if (s->drawing) {
        s->drawing->field_0C = 0;
        idx = (u32)(s->drawing - D_80220DA8);
        s->drawing->next_free_00 = D_80220DA0;
        D_80220DA0 = (u16)idx;
        s->drawing = 0;
    }
    if (s->pixels) { resource_free(s->pixels); s->pixels = 0; }
    if (s->commands) { resource_free(s->commands); s->commands = 0; }
    func_00262B68();
}
static void lc_visual_task(int state, void *data) {
    LcVisualState *s = (LcVisualState *)data;
    LcE03Task *task;
    int i, idx;
    LcVisualCallback original;
    if (state == 256) {
        s->config = lc_attack_scratch.config;
        s->source = lc_attack_scratch.source;
        s->targets = lc_attack_scratch.targets;
        s->extra = lc_attack_scratch.extra;
        s->pixels = 0; s->drawing = 0; s->commands = 0;
        s->frame = 0; s->hold = 0;
        s->delay = s->config ? s->config->data.visual.delay : 0;
        s->donor = s->config ? s->config->data.visual.donor : (int)lc_attack_scratch.donor;
        s->strike = (int)lc_attack_scratch.repeat;
        if (!s->strike && !s->delay &&
            ((s->config && s->config->data.visual.imported) ||
             (s->extra && lc_native_without_contact(s->donor))))
            s->delay = 1;
        lc_effect_bind_current(s->config);
        func_00262830(4096);
        return;
    }
    if (state == 257) { lc_vis_finish(s); return; }
    if (state != 4096) return;
    if (s->delay) { s->delay--; return; }
    if (!s->config || s->config->data.visual.imported == 0) {
        const u8 *firstFrameTargets = s->extra && lc_native_without_contact(s->donor) ? s->targets : 0;
        int strike = s->strike;
        if (s->config) {
            lc_effect_start(s->config);
            lc_audio_start(s->config, s->source[0]);
        }
        idx = s->donor;
        original = (LcVisualCallback)D_8021FCC0[idx];
        task = D_80220FE8;
        p06_pointer_80220F68 = s->source;
        p06_pointer_80220F6C = s->targets;
        if (idx >= 97 && idx <= 132) {
            D_80220F70.extended.third = s->extra;
            D_80220F70.extended.code = (s16)idx;
        } else {
            D_80220F70.code = (s16)idx;
            D_8020A2D0 = (u32)idx;
        }
        if (firstFrameTargets && idx == 94) {
            LcProjectileCueState *cue = (LcProjectileCueState *)data;
            cue->targets = firstFrameTargets;
            cue->strike = strike;
            firstFrameTargets = 0;
            original = lc_projectile_cue;
        }
        task->callback_04 = (LcE03TaskCallback)original;
        for (i = 0; i < 16; i++) {
            ResultRecord *ring = &lc_effect_ring[i];
            if ((void *)ring->value04 == (void *)task)
                ring->value08 = (s32)original;
        }
        original(256, data);
        if (task->state_08 >= 256)
            original(task->state_08, data);
        if (firstFrameTargets)
            lc_frame_impacts(firstFrameTargets, strike);
        return;
    }
)";
        if (options.attackCustomVisuals) {
            visualCode += R"(
    if (!s->drawing) {
        LcE03RenderRecord *drawing;
        lc_audio_start(s->config, s->source[0]);
        s->pixels = (u8 *)resource_alloc(8 + ((s->config->data.visual.layout.image.width + 3) & ~3) *
                                         (s->config->data.visual.format == 3 ? 4 : 2) *
                                         s->config->data.visual.layout.image.height);
        if (!s->pixels) { lc_vis_finish(s); return; }
        s->commands = (u32 *)resource_alloc(
            (s->config->data.visual.placement == 1 ? 20 * 2048 + 2 : 2048 + 2) * 4);
        if (!s->commands) { lc_vis_finish(s); return; }
        if (D_80220DA0 == 65535) { lc_vis_finish(s); return; }
        drawing = (LcE03RenderRecord *)func_00263120((void *)lc_visual_draw, 1);
        s->drawing = drawing;
        if (!drawing) { lc_vis_finish(s); return; }
        drawing->field_08 = 1000.0f;
        {
            LcVisualDrawing *view = (LcVisualDrawing *)drawing->unknown_14;
            view->pixels = s->pixels;
            view->config = s->config;
            view->source = s->source;
            view->targets = s->targets;
            view->commands = s->commands;
        }
        if (!lc_vis_load_frame(s)) { lc_vis_finish(s); return; }
        lc_frame_impacts(s->targets, s->strike);
    } else if (!s->hold) {
        s->frame++;
        if (s->frame >= s->config->data.visual.frames_or_easing) { lc_vis_finish(s); return; }
        if (!lc_vis_load_frame(s)) { lc_vis_finish(s); return; }
    }
    s->hold--;
)";
        }
        visualCode += R"(
}
typedef struct LcRepeatVisual {
    u8 *source, *targets, *extra;
    LcEffectHeader *config;
    u8 target[2], flag[2];
    u32 donor, ordinal, delay;
    LcE03Task *child;
} LcRepeatVisual;
static void lc_repeat_visual(int state, void *data) {
    LcRepeatVisual *s = (LcRepeatVisual *)data;
    LcE03Task *task = D_80220FE8;
    void *cb;
    int owner;
    if (state == 256) {
        s->source = lc_attack_scratch.source;
        s->targets = lc_attack_scratch.targets;
        s->extra = lc_attack_scratch.extra;
        s->config = lc_attack_scratch.config;
        s->donor = lc_attack_scratch.donor;
        s->ordinal = 0; s->child = 0; s->delay = 2;
        func_00262830(4096);
        return;
    }
    if (state == 257) { func_00262B68(); return; }
    if (state != 4096) return;
    if (s->delay) { --s->delay; return; }
    if (s->child && s->child->callback_04 && s->child->field_14 == task) return;
    s->child = 0;
    if (s->ordinal >= 18 || s->targets[s->ordinal] == 255) { func_00262B68(); return; }
    s->target[0] = s->targets[s->ordinal];
    s->target[1] = 255;
    s->flag[0] = s->extra ? s->extra[s->ordinal] : 0;
    s->flag[1] = 255;
    ++s->ordinal;
    p06_pointer_80220F68 = s->source;
    p06_pointer_80220F6C = s->target;
    if (s->donor >= 97 && s->donor <= 132) {
        D_80220F70.extended.third = s->flag;
        D_80220F70.extended.code = (s16)s->donor;
    } else {
        D_80220F70.code = (s16)s->donor;
        D_8020A2D0 = s->donor;
    }
    cb = (void *)D_8021FCC0[s->donor];
    if (s->config || lc_native_without_contact((int)s->donor)) {
        lc_attack_scratch.config = s->config;
        lc_attack_scratch.source = s->source;
        lc_attack_scratch.targets = s->target;
        lc_attack_scratch.extra = s->flag;
        lc_attack_scratch.donor = s->donor;
        lc_attack_scratch.repeat = 1;
        cb = (void *)lc_visual_task;
    }
    owner = lc_effect_push(s->config);
    s->child = (LcE03Task *)func_00262910(cb, task);
    lc_effect_pop(owner);
    lc_attack_scratch.repeat = 0;
}
static int lc_native_strikes(int effect) {
    return (effect >= 5 && effect <= 7) || (effect >= 13 && effect <= 15) ||
           (effect >= 21 && effect <= 23) || (effect >= 29 && effect <= 31) ||
           (effect >= 36 && effect <= 38) || (effect >= 44 && effect <= 46);
}
static int lc_native_first_victim_only(int effect) {
    switch (effect) {
    case 0: case 4: case 8: case 16: case 20: case 24: case 28: case 39: case 43:
    case 51: case 58: case 65: case 72: case 79: case 86: case 97: case 98: case 99:
    case 102: case 103: case 104: case 106: case 108: case 110: case 111: case 125:
    case 126: case 127: case 128: case 129: case 130: case 131: case 132:
        return 1;
    }
    return 0;
}
static u32 lc_native_covered_targets(int effect, int anchor) {
    float positions[4][3];
    u32 covered = 1U << anchor;
    int mode, i, actor;
    if (lc_native_first_victim_only(effect))
        return covered;
    if (effect != 42 && effect != 68 && effect != 80)
        return 0xfffffU;
    for (mode = 0; mode < (effect == 80 ? 1 : 2); mode++) {
        func_0024C57C((u8)anchor, positions[0], mode);
        for (i = 0; i < 4; i++) {
            actor = func_0024C2F8(positions[i]);
            if (actor >= 0 && actor < 20)
                covered |= 1U << actor;
        }
    }
    return covered;
}
void func_00263400(s16 code, u8 *first, u8 *second, u8 *third) {
    int i, donor, owner, repeated, imported;
    LcEffectHeader *config = 0;
    if (code >= 136 && code <= 254) {
        for (i = 1; i < 255; i++)
            if (lc_attack_settings[i].visual == code) {
                config = lc_vis_audio_base((LcEffectHeader *)lc_attack_settings[i].effect);
                break;
            }
    }
    imported = config && config->data.visual.imported;
    donor = config ? config->data.visual.donor : code;
    repeated = third && second[0] != 255 && (third[0] & 128);
    if (!repeated && third && second[0] < 20 && second[1] != 255 && D_800E9C12 == 1 && !imported)
        lc_vis_share_first_impact(second, 0xfffffU & ~lc_native_covered_targets(donor, second[0]));
    if (repeated) {
        third[0] &= 127;
        lc_vis_record_list(second);
        if (imported || !lc_native_strikes(donor) || D_800E9C12 != 1) {
            if (imported || D_800E9C12 != 1)
                donor = 135;
            lc_attack_scratch.config = config;
            lc_attack_scratch.source = first;
            lc_attack_scratch.targets = second;
            lc_attack_scratch.extra = third;
            lc_attack_scratch.donor = (u32)donor;
            lc_visual_override_cb = (void *)lc_repeat_visual;
            owner = lc_effect_push(config);
            lc_orig_func_00263400((s16)donor, first, second, third);
            lc_effect_pop(owner);
            lc_visual_override_cb = 0;
            if (lc_last_ring_slot >= 0)
                lc_effect_ring[lc_last_ring_slot].flags |= 1;
            return;
        }
    }
    if ((!config && !(third && lc_native_without_contact(donor))) || D_800E9C12 != 1) {
        lc_orig_func_00263400((s16)donor, first, second, third);
        return;
    }
    if (imported)
        donor = 135;
    lc_attack_scratch.config = config;
    lc_attack_scratch.source = first;
    lc_attack_scratch.targets = second;
    lc_attack_scratch.extra = third;
    lc_attack_scratch.donor = (u32)donor;
    lc_visual_override_cb = (void *)lc_visual_task;
    owner = lc_effect_push(config);
    lc_orig_func_00263400((s16)donor, first, second, third);
    lc_effect_pop(owner);
    lc_visual_override_cb = 0;
    if (lc_last_ring_slot >= 0)
        lc_effect_ring[lc_last_ring_slot].flags |= 1;
}
)";
        addAtkAppendix(composer, "builtin:attacks:ovl12_dispatch_impl", unit, visualCode);
    }

    // Always expand E03Task pool (24 -> 64) and guard against NULL task handles in ovl_12
    // so simultaneous multi-target physical hits and heavy AoE spells never deadlock in for(;;).
    {
        const QString taskUnit = "src/overlays/descriptor_12/effect_task_scheduler.c";
        addAtkTransform(
            composer, "builtin:attacks:ovl12_task_pool_init", taskUnit, "func_00262450",
            {{"    D_80220D80 = 24;\n"
              "    D_80220E8E = 0;\n"
              "    D_80220D8C = 0;\n"
              "    D_80220D88 = 0;\n"
              "    D_80220FE8 = 0;\n"
              "    D_80220D90 = 24;\n"
              "    D_80220EDC = resource_alloc(0xF04);",
              "    D_80220D80 = 64;\n"
              "    D_80220E8E = 0;\n"
              "    D_80220D8C = 0;\n"
              "    D_80220D88 = 0;\n"
              "    D_80220FE8 = 0;\n"
              "    D_80220D90 = 64;\n"
              "    D_80220EDC = resource_alloc(64 * sizeof(E03Task) + 65 * sizeof(E03Task *));"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_task_pool_alloc", taskUnit, "func_00262694",
            {{"    } else {\n"
              "        for (;;) {\n"
              "        }\n"
              "    }",
              "    } else {\n"
              "        return 0;\n"
              "    }"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_task_pool_inline_alloc", taskUnit, {},
            {{"static inline E03Task *e03AllocateTask(void)\n"
              "{\n"
              "    E03Task *task;\n\n"
              "    if (D_80220E8E != 0xFFFF) {\n"
              "        task = &D_80220D84[D_80220E8E];\n"
              "        D_80220E8E = task->next_free_00;\n"
              "    } else {\n"
              "        for (;;) {\n"
              "        }\n"
              "    }\n"
              "    return task;\n"
              "}",
              "static inline E03Task *e03AllocateTask(void)\n"
              "{\n"
              "    E03Task *task;\n\n"
              "    if (D_80220E8E != 0xFFFF) {\n"
              "        task = &D_80220D84[D_80220E8E];\n"
              "        D_80220E8E = task->next_free_00;\n"
              "    } else {\n"
              "        return 0;\n"
              "    }\n"
              "    return task;\n"
              "}"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_task_null_2626e4", taskUnit, "func_002626E4",
            {{"{\n    E03Task *task = taskView;",
              "{\n    E03Task *task = taskView;\n    if (task == 0) return;"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_task_null_2627e0", taskUnit, "func_002627E0",
            {{"{\n    E03Task *next;\n    E03Task *previous;",
              "{\n    E03Task *next;\n    E03Task *previous;\n    if (task == 0) return;"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_task_null_262840", taskUnit, "func_00262840",
            {{"{\n    E03Task *task = taskView;",
              "{\n    E03Task *task = taskView;\n    if (task == 0) return;"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_task_null_26285c", taskUnit, "func_0026285C",
            {{"    D_80220FE8 = task;\n    D_80220D94[--D_80220D90] = task;",
              "    if (task == 0) return 0;\n    D_80220FE8 = task;\n    D_80220D94[--D_80220D90] = task;"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_task_null_262ad4", taskUnit, "func_00262AD4",
            {{"{\n    E03Task *next;\n    E03Task *previous;",
              "{\n    E03Task *next;\n    E03Task *previous;\n    if (task == 0) return;"}});
        addAtkTransform(
            composer, "builtin:attacks:ovl12_task_null_262c04", taskUnit, "func_00262C04",
            {{"    E03Task *result;\n\n    task = parent->next_10;",
              "    E03Task *result;\n\n    if (parent == 0) return 0;\n    task = parent->next_10;"}});
    }

    // Visual edits and/or custom audio hooks in ovl_12
    if (options.attackVisualEdits || options.attackCustomAudio) {
        // effect_task_scheduler.c (#20, #21, and #45, #46 + audio scheduling if customAudio)
        const QString taskUnit = "src/overlays/descriptor_12/effect_task_scheduler.c";
        QVector<ShiftableAnchoredEdit> taskEdits{
            {"#include \"game/effect_runtime_e03_internal.h\"",
             QByteArray("#include \"game/effect_runtime_e03_internal.h\"\n") +
                 kAttackSettingsDecl + kEffectTypesDecl +
                 (options.attackCustomAudio ? QByteArray(kAudioStateDecl) : QByteArray{})},
            {"s32 func_0026285C(void *taskView, u16 command)",
             "s32 func_0026285C(void *taskView, u16 command);\n"
             "static s32 lc_orig_func_0026285C(void *taskView, u16 command)"},
            {"void *func_00262910(void *callback, void *afterView)",
             "void *func_00262910(void *callback, void *afterView);\n"
             "static void *lc_orig_func_00262910(void *callback, void *afterView)"}};
        if (options.attackCustomAudio) {
            taskEdits.append(ShiftableAnchoredEdit{
                "void func_00262450(void)",
                "void func_00262450(void);\nstatic void lc_orig_func_00262450(void)"});
            taskEdits.append(ShiftableAnchoredEdit{
                "void func_00262588(void)",
                "void func_00262588(void);\nstatic void lc_orig_func_00262588(void)"});
        }
        addAtkTransform(composer, "builtin:attacks:ovl12_task_wraps", taskUnit, {}, std::move(taskEdits));

        QByteArray taskImpl = R"(
static LcEffectHeader *lc_ts_audio_base(LcEffectHeader *p) {
    return (p && p->signature == 0x4c434658U && p->version == 0x30303033U)
        ? (LcEffectHeader *)((u8 *)p + p->data.offsets.visual) : p;
}
static LcEffectHeader *lc_ts_config(int id) {
    LcEffectHeader *p;
    if (id < 1 || id > 254) return 0;
    p = lc_ts_audio_base((LcEffectHeader *)lc_attack_settings[id].effect);
    return p && p->signature == 0x4c434658U && p->version == 0x30303032U ? p : 0;
}
static int lc_ts_idx(void *p, void *base, int stride) {
    u32 offset = (u32)p - (u32)base;
    return offset < (u32)(stride * 256) && offset % (u32)stride == 0 ? (int)(offset / (u32)stride) : -1;
}
int lc_effect_push(void *p) {
    int id, old = (int)lc_effect_state.active_id;
    lc_effect_state.active_id = 0;
    if (!p) return old;
    for (id = 1; id < 255; id++) {
        LcEffectHeader *raw = (LcEffectHeader *)lc_attack_settings[id].effect;
        if (lc_ts_config(id) == p || (raw && raw->version == 0x30303033U && lc_ts_audio_base(raw) == p)) {
            lc_effect_state.active_id = (u32)id;
            break;
        }
    }
    return old;
}
void lc_effect_pop(int old) {
    lc_effect_state.active_id = (u32)old;
}
void lc_effect_start(void *vp) {
    LcEffectHeader *p = (LcEffectHeader *)vp;
    if (p->signature == 0x4c434658U && p->version == 0x30303032U) {
        p->data.visual.content.edits.elapsed = 0;
        p->data.visual.content.edits.running = 1;
    }
}
void lc_effect_bind_current(void *p) {
    int at = lc_ts_idx(D_80220FE8, D_80220D84, sizeof(E03Task));
    lc_effect_push(p);
    if (at >= 0) lc_effect_state.tasks[at] = lc_effect_state.active_id;
}
s32 func_0026285C(void *taskView, u16 command) {
    int at;
    u32 old;
    s32 res;
    if (taskView == 0) return 0;
    at = lc_ts_idx(taskView, D_80220D84, sizeof(E03Task));
    old = lc_effect_state.active_id;
    if (at >= 0) {
        if (command == 256)
            lc_effect_state.tasks[at] = lc_effect_state.active_id;
        lc_effect_state.active_id = lc_effect_state.tasks[at];
    } else {
        lc_effect_state.active_id = 0;
    }
    res = lc_orig_func_0026285C(taskView, command);
    lc_effect_state.active_id = old;
    return res;
}
void *func_00262910(void *callback, void *afterView) {
    u32 owner = lc_effect_state.active_id;
    void *p = lc_orig_func_00262910(callback, afterView);
    int at = lc_ts_idx(p, D_80220D84, sizeof(E03Task));
    if (at >= 0) lc_effect_state.tasks[at] = owner;
    lc_effect_state.active_id = owner;
    return p;
}
)";
        if (options.attackCustomAudio) {
            taskImpl += R"(
typedef struct LcSampleBank {
    u32 reserved[4], flags;
    u8 data[108], effects[1];
} LcSampleBank;
extern int (*g_func_0024BCE8_callbacks[])(u8);
extern void func_0024E9BC(s32, u8, s32);
extern void func_00208DC8(void *, int);
extern void lc_audio_submit(void *, int);
extern void func_000121b4(void *, u32);
extern void func_0001237c(void *);
extern void func_0001242c(void *, void *);
extern int func_00013f24(void *, int, int, int, int);

static LcEffectAudio *lc_ts_audio(int owner) {
    LcEffectHeader *p;
    if (owner < 1 || owner > 254) return 0;
    p = (LcEffectHeader *)lc_attack_settings[owner].effect;
    return (p && p->signature == 0x4c434658U && p->version == 0x30303033U)
        ? (LcEffectAudio *)((u8 *)p + p->data.offsets.audio) : 0;
}
static void lc_ts_emit_audio(LcEffectAudioRow *row, int actor, int context) {
    u32 old = lc_effect_state.bypass_audio;
    lc_effect_state.bypass_audio = 1;
    if (row->offset) {
        u32 *bank = (u32 *)row->source;
        if (bank && bank[0] == 0x4c43534eU && bank[1] == 0x44303031U) {
            int type = actor < 20 ? 0 : (u8)(actor - 20) < 27 ? 1 : (u8)(actor - 47) < 40 ? 2 : -1;
            int side = type < 0 || g_func_0024BCE8_callbacks[type]((u8)actor) >= 0;
            lc_audio_submit(bank, side);
        } else {
            LcSampleBank *samples = (LcSampleBank *)bank;
            u8 *fx = samples->effects;
            if (!(samples->flags & (1u << 31))) {
                func_000121b4(samples, 0);
                func_0001237c(fx);
                func_0001242c(fx, samples);
            }
            func_00013f24(fx, 0, 128, 128, -1);
        }
    } else if (row->cue >= 0) {
        func_0024E9BC(context, (u8)actor, row->cue);
    } else {
        func_00208DC8((void *)context, row->request);
    }
    lc_effect_state.bypass_audio = old;
}
void lc_audio_tick(void) {
    u32 i = 0, j;
    while (i < lc_audio_state.count) {
        LcDelayedCue *q = &lc_audio_state.cues[i];
        if (q->due > lc_audio_state.clock) {
            ++i;
            continue;
        }
        lc_ts_emit_audio(q->row, q->actor, q->context);
        --lc_audio_state.count;
        for (j = i; j < lc_audio_state.count; ++j)
            lc_audio_state.cues[j] = lc_audio_state.cues[j + 1];
    }
    ++lc_audio_state.clock;
}
void func_00262450(void) {
    lc_audio_state.clock = lc_audio_state.count = lc_effect_state.bypass_audio = 0;
    lc_orig_func_00262450();
}
void func_00262588(void) {
    lc_audio_state.count = 0;
    lc_orig_func_00262588();
}
static void lc_ts_schedule(LcEffectAudio *a, int anchor, int actor, int context) {
    int i;
    for (i = 0; i < (int)a->count; ++i) {
        LcEffectAudioRow *r = &a->rows[i];
        if (r->anchor != anchor) continue;
        if (r->offset) r->source = (void *)((u8 *)a + r->offset);
        if (!r->delay)
            lc_ts_emit_audio(r, actor, context);
        else if (lc_audio_state.count < 256) {
            LcDelayedCue *q = &lc_audio_state.cues[lc_audio_state.count++];
            q->row = r; q->actor = actor; q->context = context;
            q->due = lc_audio_state.clock + r->delay;
        }
    }
}
void lc_audio_start(LcEffectHeader *config, int actor) {
    int i;
    for (i = 1; i < 255; ++i) {
        LcEffectAudio *a = lc_ts_audio(i);
        if (a && lc_ts_audio_base((LcEffectHeader *)lc_attack_settings[i].effect) == config) {
            lc_ts_schedule(a, -1, actor, 0);
            return;
        }
    }
}
int lc_attack_edit_sound_try(s32 context, u8 actor, s32 cue) {
    LcEffectAudio *a = lc_ts_audio((int)lc_effect_state.active_id);
    if (a && !lc_effect_state.bypass_audio) {
        lc_ts_schedule(a, cue, actor, context);
        return 1;
    }
    return 0;
}
)";
        }
        addAtkAppendix(composer, "builtin:attacks:ovl12_task_impl", taskUnit, taskImpl);

        // effect_render_queue.c (#38 always when edits||audio; #35, #36 + scene_wrap when edits)
        const QString rqUnit = "src/overlays/descriptor_12/effect_render_queue.c";
        QVector<ShiftableAnchoredEdit> rqEdits{
            {"#include \"game/effect_runtime_e03_internal.h\"",
             QByteArray("#include \"game/effect_runtime_e03_internal.h\"\n") + kAttackSettingsDecl + kEffectTypesDecl +
                 (options.attackCustomAudio ? QByteArray("extern void lc_audio_tick(void);\n") : QByteArray{}) +
                 (options.attackVisualEdits
                      ? QByteArray("extern u32 lc_effect_packet_count(void);\n"
                                   "extern E03Pool80 *lc_effect_packet_base(void);\n")
                      : QByteArray{})},
            {"void func_00262DD4(u16 value)",
             "void func_00262DD4(u16 value);\nstatic void lc_orig_func_00262DD4(u16 value)"}};
        if (options.attackVisualEdits) {
            rqEdits.append(ShiftableAnchoredEdit{
                "void *func_00263074(void)",
                "void *func_00263074(void);\nstatic void *lc_orig_func_00263074(void)"});
            rqEdits.append(ShiftableAnchoredEdit{
                "void *func_00263120(void *callback, s32 value)",
                "void *func_00263120(void *callback, s32 value);\n"
                "static void *lc_orig_func_00263120(void *callback, s32 value)"});
        }
        addAtkTransform(composer, "builtin:attacks:ovl12_rq_wraps", rqUnit, {}, std::move(rqEdits));

        QByteArray rqImpl;
        if (options.attackVisualEdits) {
            rqImpl += readAtkFile("effect-colors.c") + "\n";
            rqImpl += R"(
static LcEffectHeader *lc_rq_config(int id) {
    LcEffectHeader *p;
    if (id < 1 || id > 254) return 0;
    p = (LcEffectHeader *)lc_attack_settings[id].effect;
    if (p && p->signature == 0x4c434658U && p->version == 0x30303033U)
        p = (LcEffectHeader *)((u8 *)p + p->data.offsets.visual);
    return p && p->signature == 0x4c434658U && p->version == 0x30303032U ? p : 0;
}
static int lc_rq_idx(void *p, void *base, int stride, int skip) {
    u32 offset = (u32)p - (u32)base - (u32)skip;
    return offset < (u32)(stride * 256) && offset % (u32)stride == 0 ? (int)(offset / (u32)stride) : -1;
}
void *func_00263074(void) {
    void *p = lc_orig_func_00263074();
    int at = lc_rq_idx(p, D_80220DA8, sizeof(E03RenderRecord), 0);
    if (at >= 0) lc_effect_state.screens[at] = lc_effect_state.active_id;
    return p;
}
void *func_00263120(void *callback, s32 value) {
    void *p = lc_orig_func_00263120(callback, value);
    int at = lc_rq_idx(p, D_80220DA8, sizeof(E03RenderRecord), 0);
    if (at >= 0) lc_effect_state.screens[at] = lc_effect_state.active_id;
    return p;
}
static void lc_rq_viewport(LcEffectViewport *p) {
    u32 *out = (u32 *)g_display_list_cursor;
    out[0] = 0xdc080008U;
    out[1] = (u32)p;
    g_display_list_cursor = (void *)(out + 2);
}
static int lc_rq_coord(int value, int centre, int scale, int offset) {
    return (value - centre) * scale / 100 + centre + offset * 4;
}
static int lc_rq_clamp(int value, int maximum) {
    return value < 0 ? 0 : value > maximum ? maximum : value;
}
static void lc_rq_motion(LcEffectHeader *c, int *x, int *y) {
    int elapsed, t, mode, duration = c->data.visual.layout.motion.duration;
    *x = c->data.visual.content.edits.x;
    *y = c->data.visual.content.edits.y;
    if (!duration || !c->data.visual.content.edits.running) return;
    elapsed = (int)c->data.visual.content.edits.elapsed - (int)c->data.visual.layout.motion.start;
    if (elapsed < 0) return;
    t = duration <= 1 ? 1000 : lc_rq_clamp(elapsed * 1000 / (duration - 1), 1000);
    mode = c->data.visual.frames_or_easing;
    if (mode == 1) t = t * t / 1000;
    else if (mode == 2) t = 1000 - (1000 - t) * (1000 - t) / 1000;
    else if (mode == 3) t = t * t * (3000 - 2 * t) / 1000000;
    *x += (c->data.visual.x - *x) * t / 1000;
    *y += (c->data.visual.y - *y) * t / 1000;
}
static void lc_rq_moving_viewport(LcEffectHeader *c, int x, int y) {
    u32 *out = (u32 *)g_display_list_cursor;
    LcEffectViewport *view = (LcEffectViewport *)(out + 2);
    out[0] = 0xde010000U;
    out[1] = (u32)(out + 6);
    *view = c->data.visual.content.edits.viewport;
    view->translation[0] = (s16)(640 + x * 4);
    view->translation[1] = (s16)(480 + y * 4);
    out[6] = 0xdc080008U;
    out[7] = (u32)view;
    g_display_list_cursor = (void *)(out + 8);
}
static void lc_rq_appearance(u32 *first, u32 *end, LcEffectHeader *c) {
    int scale = c->data.visual.content.edits.scale, dx = c->data.visual.content.edits.x,
        dy = c->data.visual.content.edits.y, op;
    int left, top, right, bottom, x, y, s, t, ds, dt;
    if (end < first || end - first > 65536) return;
    lc_rq_motion(c, &dx, &dy);
    for (; first + 1 < end; first += 2) {
        op = (int)(first[0] >> 24);
        if ((op == 0xfa || op == 0xfb) && c->data.visual.content.edits.color_mode)
            first[1] = lc_effect_color(first[1], c->data.visual.content.edits.color_mode,
                                       c->data.visual.content.edits.hue,
                                       c->data.visual.content.edits.color);
        if ((scale != 100 || dx || dy) && (op == 0xe4 || op == 0xe5 || op == 0xf6)) {
            left = lc_rq_coord((int)((first[1] >> 12) & 4095), 640, scale, dx);
            top = lc_rq_coord((int)(first[1] & 4095), 480, scale, dy);
            right = lc_rq_coord((int)((first[0] >> 12) & 4095), 640, scale, dx);
            bottom = lc_rq_coord((int)(first[0] & 4095), 480, scale, dy);
            x = lc_rq_clamp(left, 1280);
            y = lc_rq_clamp(top, 960);
            first[0] = (first[0] & 0xff000000U) | ((u32)lc_rq_clamp(right, 1280) << 12) | (u32)lc_rq_clamp(bottom, 960);
            first[1] = (first[1] & 0xff000000U) | ((u32)x << 12) | (u32)y;
            if (op != 0xf6 && first + 5 < end && first[2] >> 24 == 0xe1 && first[4] >> 24 == 0xf1) {
                ds = (s16)(first[5] >> 16) * 100 / scale;
                dt = (s16)first[5] * 100 / scale;
                s = (s16)(first[3] >> 16) + (op == 0xe5 ? y - top : x - left) * ds / 128;
                t = (s16)first[3] + (op == 0xe5 ? x - left : y - top) * dt / 128;
                first[3] = ((u32)(u16)s << 16) | (u16)t;
                first[5] = ((u32)(u16)ds << 16) | (u16)dt;
            }
        }
    }
}
static int lc_rq_draw(void *node, int screen) {
    int at = screen ? lc_rq_idx(node, D_80220DA8, sizeof(E03RenderRecord), 0)
                    : lc_rq_idx(node, lc_effect_packet_base(), sizeof(E03Pool80), 4);
    u32 old = lc_effect_state.active_id;
    int changed, result, dx = 0, dy = 0;
    LcEffectHeader *c;
    u32 *first;
    if (at < 0) return 0;
    lc_effect_state.active_id = screen ? lc_effect_state.screens[at] : lc_effect_state.packets[at];
    c = lc_rq_config((int)lc_effect_state.active_id);
    if (c) lc_rq_motion(c, &dx, &dy);
    changed = c && (c->data.visual.content.edits.scale != 100 || dx || dy);
    if (changed) {
        if (c->data.visual.layout.motion.duration) lc_rq_moving_viewport(c, dx, dy);
        else lc_rq_viewport(&c->data.visual.content.edits.viewport);
    }
    first = (u32 *)g_display_list_cursor;
    if (screen) {
        lc_effect_state.screen_draw[at](node);
        result = 0;
    } else {
        result = lc_effect_state.packet_draw[at](node);
    }
    if (c) lc_rq_appearance(first, (u32 *)g_display_list_cursor, c);
    if (changed) lc_rq_viewport(&c->data.visual.content.edits.original);
    lc_effect_state.active_id = old;
    return result;
}
static int lc_rq_packet_draw(void *p) { return lc_rq_draw(p, 0); }
static void lc_rq_screen_draw(void *p) { lc_rq_draw(p, 1); }
void lc_attack_edit_scene_wrap(void (*orig)(void)) {
    u32 i, count = lc_effect_packet_count();
    E03Pool80 *base = lc_effect_packet_base();
    if (count > 256) { orig(); return; }
    for (i = 0; i < count; i++) {
        if (lc_effect_state.packets[i] && base[i].field_04) {
            lc_effect_state.packet_draw[i] = (LcDrawCallback)base[i].field_04;
            base[i].field_04 = (u32)lc_rq_packet_draw;
        }
    }
    orig();
    for (i = 0; i < count; i++)
        if (base[i].field_04 == (u32)lc_rq_packet_draw)
            base[i].field_04 = (u32)lc_effect_state.packet_draw[i];
}
void func_00262DD4(u16 value) {
    int i, count = D_80220DA4;
    E03RenderRecord *base = D_80220DA8;
    if (count > 256) {
        lc_orig_func_00262DD4(value);
        return;
    }
    for (i = 0; i < count; i++) {
        if (lc_effect_state.screens[i] && base[i].callback_04) {
            lc_effect_state.screen_draw[i] = (void (*)(void *))base[i].callback_04;
            base[i].callback_04 = (E03RenderCallback)lc_rq_screen_draw;
        }
    }
    lc_orig_func_00262DD4(value);
    for (i = 0; i < count; i++)
        if (base[i].callback_04 == (E03RenderCallback)lc_rq_screen_draw)
            base[i].callback_04 = (E03RenderCallback)lc_effect_state.screen_draw[i];
    if (value == 1) {
        for (i = 1; i < 255; i++) {
            LcEffectHeader *c = lc_rq_config(i);
            if (c && c->data.visual.layout.motion.duration &&
                c->data.visual.content.edits.running && c->data.visual.content.edits.elapsed < 600)
                c->data.visual.content.edits.elapsed++;
        }
)";
            if (options.attackCustomAudio)
                rqImpl += "        lc_audio_tick();\n";
            rqImpl += "    }\n}\n";
        } else {
            rqImpl += R"(
void func_00262DD4(u16 value) {
    lc_orig_func_00262DD4(value);
    if (value == 1)
        lc_audio_tick();
}
)";
        }
        addAtkAppendix(composer, "builtin:attacks:ovl12_rq_impl", rqUnit, rqImpl);
    }

    if (options.attackVisualEdits) {
        // #22 effect_object_pool_and_animation.c
        {
            const QString unit = "src/overlays/descriptor_12/effect_object_pool_and_animation.c";
            addAtkTransform(
                composer, "builtin:attacks:ovl12_graphic_wrap", unit, {},
                {{"#include \"game/effect_runtime_e03_internal.h\"",
                  QByteArray("#include \"game/effect_runtime_e03_internal.h\"\n") + kEffectTypesDecl},
                 {"void *func_00262328(void *callback)",
                  "void *func_00262328(void *callback);\nstatic void *lc_orig_func_00262328(void *callback)"}});
            addAtkAppendix(
                composer, "builtin:attacks:ovl12_graphic_impl", unit, R"(
static int lc_graphic_call(u32 state, E03Pool94 *node) {
    u32 offset = (u32)node - (u32)D_80220D6C;
    int at = offset < (u32)(sizeof(E03Pool94) * 256) && offset % sizeof(E03Pool94) == 0
        ? (int)(offset / sizeof(E03Pool94)) : -1;
    u32 old = lc_effect_state.active_id;
    int result = 0;
    if (at >= 0) {
        lc_effect_state.active_id = lc_effect_state.graphics[at].id;
        result = lc_effect_state.graphics[at].callback(state, node);
    }
    lc_effect_state.active_id = old;
    return result;
}
void *func_00262328(void *callback) {
    E03Pool94 *p = (E03Pool94 *)lc_orig_func_00262328(callback);
    u32 offset = (u32)p - (u32)D_80220D6C;
    int at = offset < (u32)(sizeof(E03Pool94) * 256) && offset % sizeof(E03Pool94) == 0
        ? (int)(offset / sizeof(E03Pool94)) : -1;
    if (at >= 0) {
        lc_effect_state.graphics[at].id = lc_effect_state.active_id;
        lc_effect_state.graphics[at].callback = (int (*)(u32, void *))callback;
        if (lc_effect_state.active_id)
            p->callback_04 = lc_graphic_call;
    }
    return p;
}
)");
        }

        // #23, #24 effect_resource_cache.c
        {
            const QString unit = "src/overlays/descriptor_12/effect_resource_cache.c";
            addAtkTransform(
                composer, "builtin:attacks:ovl12_cache_wraps", unit, {},
                {{"#include \"common/types.h\"",
                  QByteArray("#include \"common/types.h\"\n") + kAttackSettingsDecl + kEffectTypesDecl},
                 {"static ResourceSlot *func_00260828(s32 value, s32 key04, s32 key08)",
                  "static ResourceSlot *func_00260828(s32 value, s32 key04, s32 key08);\n"
                  "static ResourceSlot *lc_orig_func_00260828(s32 value, s32 key04, s32 key08)"},
                 {"ResourceSlot *func_00260B98(void)",
                  "ResourceSlot *func_00260B98(void);\nstatic ResourceSlot *lc_orig_func_00260B98(void)"}});
            addAtkAppendix(
                composer, "builtin:attacks:ovl12_cache_impl", unit, R"(
static LcEffectHeader *lc_cache_config(int id) {
    LcEffectHeader *p;
    if (id < 1 || id > 254) return 0;
    p = (LcEffectHeader *)lc_attack_settings[id].effect;
    if (p && p->signature == 0x4c434658U && p->version == 0x30303033U)
        p = (LcEffectHeader *)((u8 *)p + p->data.offsets.visual);
    return p && p->signature == 0x4c434658U && p->version == 0x30303032U ? p : 0;
}
static int lc_cache_named(int id) {
    return lc_cache_config((int)lc_effect_state.active_id) && id > 0 && id < 65536
        ? ((int)lc_effect_state.active_id << 16) | id : id;
}
ResourceSlot *func_00260B98(void) {
    ResourceSlot *p = lc_orig_func_00260B98();
    u32 offset = (u32)p - (u32)D_80220CA8;
    int at = offset < (u32)(sizeof(ResourceSlot) * 256) && offset % sizeof(ResourceSlot) == 0
        ? (int)(offset / sizeof(ResourceSlot)) : -1;
    if (at >= 0)
        lc_effect_state.cache[at] = lc_cache_config((int)lc_effect_state.active_id) ? lc_effect_state.active_id : 0;
    return p;
}
static ResourceSlot *func_00260828(s32 value, s32 key04, s32 key08) {
    int i, count = D_80220CA0;
    ResourceSlot *p = D_80220CA8;
    if (count <= 256) {
        for (i = 0; i < count; i++, p++) {
            if (lc_effect_state.cache[i] && p->unknown00 && p->code02 >= 3 && p->code02 <= 8 &&
                p->key04 > 0 && p->key04 < 65536)
                p->key04 |= (s32)(lc_effect_state.cache[i] << 16);
        }
    }
    return lc_orig_func_00260828(value, value >= 3 && value <= 8 ? lc_cache_named(key04) : key04, key08);
}
)");
        }

        // #25..#32 effect_resource_loading_and_relocation.c
        {
            const QString unit = "src/overlays/descriptor_12/effect_resource_loading_and_relocation.c";
            addAtkTransform(
                composer, "builtin:attacks:ovl12_res_wraps", unit, {},
                {{"#include \"game/effect_model_e06_internal.h\"",
                  QByteArray("#include \"game/effect_model_e06_internal.h\"\n") + kAttackSettingsDecl + kEffectTypesDecl},
                 {"static void *func_00260F30(u16 code, s32 index)",
                  "void *func_00260F30(u16 code, s32 index);\n"
                  "static void *lc_orig_func_00260F30(u16 code, s32 index)"},
                 {"void *func_002611F4(s32 key04)",
                  "void *func_002611F4(s32 key04);\nstatic void *lc_orig_func_002611F4(s32 key04)"},
                 {"void *func_002612B4(s32 key04)",
                  "void *func_002612B4(s32 key04);\nstatic void *lc_orig_func_002612B4(s32 key04)"},
                 {"void *func_00261368(s32 key04)",
                  "void *func_00261368(s32 key04);\nstatic void *lc_orig_func_00261368(s32 key04)"},
                 {"void *func_00261410(s32 key04)",
                  "void *func_00261410(s32 key04);\nstatic void *lc_orig_func_00261410(s32 key04)"},
                 {"void *func_002614B8(s32 key04)",
                  "void *func_002614B8(s32 key04);\nstatic void *lc_orig_func_002614B8(s32 key04)"},
                 {"void *func_00261560(s32 key04)",
                  "void *func_00261560(s32 key04);\nstatic void *lc_orig_func_00261560(s32 key04)"},
                 {"void *func_00261608(u16 code, s32 key04)",
                  "void *func_00261608(u16 code, s32 key04);\nstatic void *lc_orig_func_00261608(u16 code, s32 key04)"}});
            QByteArray resImpl = "extern u32 lc_effect_color(u32, int, int, u32);\n";
            resImpl += R"(
typedef struct LcEffectVertex {
    u8 position[12];
    u32 color;
} LcEffectVertex;
static LcEffectHeader *lc_res_config(int id) {
    LcEffectHeader *p;
    if (id < 1 || id > 254) return 0;
    p = (LcEffectHeader *)lc_attack_settings[id].effect;
    if (p && p->signature == 0x4c434658U && p->version == 0x30303033U)
        p = (LcEffectHeader *)((u8 *)p + p->data.offsets.visual);
    return p && p->signature == 0x4c434658U && p->version == 0x30303032U ? p : 0;
}
static int lc_res_named(int id) {
    return lc_res_config((int)lc_effect_state.active_id) && id > 0 && id < 65536
        ? ((int)lc_effect_state.active_id << 16) | id : id;
}
void *func_002611F4(s32 key04) { return lc_orig_func_002611F4(lc_res_named(key04)); }
void *func_002612B4(s32 key04) { return lc_orig_func_002612B4(lc_res_named(key04)); }
void *func_00261368(s32 key04) { return lc_orig_func_00261368(lc_res_named(key04)); }
void *func_00261410(s32 key04) { return lc_orig_func_00261410(lc_res_named(key04)); }
void *func_002614B8(s32 key04) { return lc_orig_func_002614B8(lc_res_named(key04)); }
void *func_00261560(s32 key04) { return lc_orig_func_00261560(lc_res_named(key04)); }
void *func_00261608(u16 code, s32 key04) {
    return lc_orig_func_00261608(code, code >= 3 && code <= 8 ? lc_res_named(key04) : key04);
}
void *func_00260F30(u16 code, s32 index) {
    LcEffectHeader *c;
    LcEffectArtwork *row;
    u8 *data;
    u32 *words;
    int size, i, j, art_hue = 0;
    u32 key, art_color = 0;
    if (code >= 3 && code <= 8)
        index = lc_res_named(index);
    c = lc_res_config((int)((u32)index >> 16));
    data = (u8 *)lc_orig_func_00260F30(code, c ? (index & 65535) : index);
    if (!c || !data || (code != 4 && code != 7 && code != 8 && code != 6))
        return data;
    size = (int)func_0000ABE0((const u8 *)D_80220F20);
    words = (u32 *)data;
    if (size < 4 || size > 1024 * 1024 || size % 4)
        return data;
    if (code == 6) {
        int mesh = index & 65535, at, count;
        if (c->data.visual.content.edits.color_mode && mesh >= 647 && mesh <= 653 && size >= 8 &&
            (words[0] >> 24) == 1 && (words[1] >> 24) == 14) {
            at = (int)(words[1] & 0xffffffU);
            count = (int)((words[0] >> 12) & 255U);
            if (at >= 8 && count > 0 && at + count * (int)sizeof(LcEffectVertex) <= size) {
                LcEffectVertex *vertices = (LcEffectVertex *)(data + at);
                for (i = 0; i < count; i++)
                    vertices[i].color = lc_effect_color(
                        vertices[i].color, c->data.visual.content.edits.color_mode,
                        c->data.visual.content.edits.hue, c->data.visual.content.edits.color);
            }
        }
        return data;
    }
    key = ((u32)code << 16) | ((u32)index & 65535U);
    for (i = 0; i < (int)c->data.visual.content.edits.count; i++) {
        row = &c->data.visual.content.edits.artwork[i];
        if (row->key == key && row->size == (u32)size) {
            for (j = 0; j < size; j++)
                data[j] = ((u8 *)c)[row->offset + (u32)j];
            art_hue = row->hue;
            art_color = row->color;
            break;
        }
    }
    if (c->data.visual.content.edits.color_mode)
        for (i = 0; i < size / 4; i++)
            words[i] = lc_effect_color(words[i], c->data.visual.content.edits.color_mode,
                                       c->data.visual.content.edits.hue,
                                       c->data.visual.content.edits.color);
    if (art_color || art_hue)
        for (i = 0; i < size / 4; i++)
            words[i] = lc_effect_color(words[i], art_color ? 2 : 1, art_hue, art_color - 1U);
    return data;
}
)";
            addAtkAppendix(composer, "builtin:attacks:ovl12_res_impl", unit, resImpl);
        }

        // #33, #34 effect_scene_node_pool.c
        {
            const QString unit = "src/overlays/descriptor_12/effect_scene_node_pool.c";
            addAtkTransform(
                composer, "builtin:attacks:ovl12_node_wraps", unit, {},
                {{"#include \"game/effect_runtime_e03_internal.h\"",
                  QByteArray("#include \"game/effect_runtime_e03_internal.h\"\n") + kEffectTypesDecl},
                 {"void *func_00261D24(void)",
                  "void *func_00261D24(void);\nstatic void *lc_orig_func_00261D24(void)"},
                 {"void *func_00261DA8(void *value)",
                  "void *func_00261DA8(void *value);\nstatic void *lc_orig_func_00261DA8(void *value)"}});
            addAtkAppendix(
                composer, "builtin:attacks:ovl12_node_impl", unit, R"(
u32 lc_effect_packet_count(void) { return D_80220D54; }
E03Pool80 *lc_effect_packet_base(void) { return D_80220D58; }
void *func_00261D24(void) {
    void *p = lc_orig_func_00261D24();
    u32 offset = (u32)p - (u32)D_80220D58 - 4U;
    int at = offset < (u32)(sizeof(E03Pool80) * 256) && offset % sizeof(E03Pool80) == 0
        ? (int)(offset / sizeof(E03Pool80)) : -1;
    if (at >= 0) lc_effect_state.packets[at] = lc_effect_state.active_id;
    return p;
}
void *func_00261DA8(void *value) {
    void *p = lc_orig_func_00261DA8(value);
    u32 offset = (u32)p - (u32)D_80220D58 - 4U;
    int at = offset < (u32)(sizeof(E03Pool80) * 256) && offset % sizeof(E03Pool80) == 0
        ? (int)(offset / sizeof(E03Pool80)) : -1;
    if (at >= 0) lc_effect_state.packets[at] = lc_effect_state.active_id;
    return p;
}
)");
        }
        // HIGH-C4: Guard D_801CECF0[96][2] resolution-table bounds for custom effect IDs >= 96.
        addAtkTransform(
            composer, "builtin:attacks:ovl10_resolution_bounds",
            "src/overlays/descriptor_10/battle_art_tables.c", {},
            {{"    return D_801CECF0[index & 0xFF][0];",
              "    return (u32)(index & 0xFF) < 96U ? D_801CECF0[index & 0xFF][0] : 0;"},
             {"    return D_801CECF0[index & 0xFF][1] & 0xF;",
              "    return (u32)(index & 0xFF) < 96U ? (D_801CECF0[index & 0xFF][1] & 0xF) : 0;"}});
    }

    // =========================================================================
    // E. slab:resource-loader-00213b10:
    //    battle_command_playback.c (#40), battle_effect_pool_and_animations.c (#54),
    //    battle_strike_contact.c (#41 + attack-strikes.c)
    // =========================================================================
    {
        const QString unit = "src/battle/battle_command_playback.c";
        addAtkTransform(
            composer, "builtin:attacks:playback_decls", unit, {},
            {{"extern void battle_show_attack_name_panel(void *, int);",
              QByteArray("extern void battle_show_attack_name_panel(void *, int);\n") +
                  kAttackSettingsDecl +
                  kCaptionStateDecl +
                  "static u8 lc_visual_donor(u8 code) {\n"
                  "    int i;\n"
                  "    if (code < 136) return code;\n"
                  "    for (i = 1; i < 255; i++) {\n"
                  "        if (lc_attack_settings[i].visual == code) {\n"
                  "            const u8 *p = (const u8 *)lc_attack_settings[i].effect;\n"
                  "            if (p) {\n"
                  "                const u32 *w = (const u32 *)p;\n"
                  "                if (w[0] == 0x4c434658U && w[1] == 0x30303033U)\n"
                  "                    p += w[3];\n"
                  "                {\n"
                  "                    u16 donor = *(const u16 *)(p + 14);\n"
                  "                    return donor < 136U ? (u8)donor : 135U;\n"
                  "                }\n"
                  "            }\n"
                  "            break;\n"
                  "        }\n"
                  "    }\n"
                  "    return 135U;\n"
                  "}\n"
                  "void lc_attack_caption_name(int id, int side) {\n"
                  "    lc_caption_state.pending = (u32)(id + 1);\n"
                  "    battle_show_attack_name_panel((void *)attack_get_name(id), side);\n"
                  "    lc_caption_state.pending = 0;\n"
                  "}\n"
                  "extern int lc_strike_command(u8 *);\n"
                  "extern u8 *lc_strike_targets(void);\n"
                  "extern u8 *lc_strike_flags(void);\n"
                  "extern int lc_strike_result(void *, u32);\n"
                  "extern void lc_strike_end(void);\n"
                  "static u8 lc_phys_src[16][12];\n"
                  "static u8 lc_phys_dst[16][20];\n"
                  "static u8 lc_phys_flg[16][20];\n"
                  "static u8 lc_phys_ring;"}});
        addAtkTransform(
            composer, "builtin:attacks:playback_hooks", unit, "func_0021EBBC",
            {{"        case 0x16: { /* 21EC6C */\n"
              "            u8 *firstEnd, *secondEnd, *scan;\n"
              "            int slot;\n"
              "            TerminalCommandRecord *source;",
              "        case 0x16: { /* 21EC6C */\n"
              "            u8 *firstEnd, *secondEnd, *scan;\n"
              "            int slot;\n"
              "            int lc_repeated = lc_strike_command(command);\n"
              "            TerminalCommandRecord *source;"},
             {"            g_battle_command_stream->mode = command[4];",
              "            g_battle_command_stream->mode = lc_visual_donor(command[4]);"},
             {"            bcopy(command + 5, source->bytesD2, 12);\n"
              "            bcopy(firstEnd + 1, source->bytesDE, 12);\n"
              "            bcopy(secondEnd + 1, source->bytesEA, 12);",
              "            bcopy(command + 5, source->bytesD2, 12);\n"
              "            bcopy(firstEnd + 1, source->bytesDE, 12);\n"
              "            bcopy(secondEnd + 1, source->bytesEA, 12);\n"
              "            source->bytesD2[11] = 255;\n"
              "            source->bytesDE[11] = 255;\n"
              "            source->bytesEA[11] = 255;"},
             {"            func_0025FC94(command[4], source->bytesD2, source->bytesDE, source->bytesEA);",
              "            func_0025FC94(command[4], source->bytesD2,\n"
              "                          lc_repeated ? lc_strike_targets() : source->bytesDE,\n"
              "                          lc_repeated ? lc_strike_flags() : source->bytesEA);"},
             {"        case 0x17: { /* 21F174 */\n"
              "            TerminalCommandRecord *source = battle_roster_lookup_actor(command[5]);",
              "        case 0x42: {\n"
              "            u8 *firstEnd = command + 5;\n"
              "            u8 *secondEnd;\n"
              "            TerminalCommandRecord *source;\n"
              "            u32 ring = lc_phys_ring++ & 15u;\n"
              "            u8 *srcBuf = lc_phys_src[ring];\n"
              "            u8 *dstBuf = lc_phys_dst[ring];\n"
              "            u8 *flgBuf = lc_phys_flg[ring];\n"
              "            int n = 0;\n"
              "            while (*firstEnd != 255) {\n"
              "                if (n < 11) srcBuf[n++] = *firstEnd;\n"
              "                firstEnd++;\n"
              "            }\n"
              "            srcBuf[n] = 255;\n"
              "            secondEnd = firstEnd + 1;\n"
              "            n = 0;\n"
              "            while (*secondEnd != 255) {\n"
              "                if (n < 19) dstBuf[n++] = *secondEnd;\n"
              "                secondEnd++;\n"
              "            }\n"
              "            dstBuf[n] = 255;\n"
              "            {\n"
              "                u8 *flgSrc = secondEnd + 1;\n"
              "                n = 0;\n"
              "                while (*flgSrc != 255) {\n"
              "                    if (n < 19) flgBuf[n++] = *flgSrc;\n"
              "                    flgSrc++;\n"
              "                }\n"
              "                flgBuf[n] = 255;\n"
              "            }\n"
              "            source = battle_roster_lookup_actor(command[5]);\n"
              "            if (dstBuf[0] == 255 && source != 0) {\n"
              "                dstBuf[0] = battle_actor_is_side_zero(source) ? 0x18 : 0x2A;\n"
              "                dstBuf[1] = 255;\n"
              "            }\n"
              "            func_0025FC94(command[4], srcBuf, dstBuf, flgBuf);\n"
              "            goto advance_command;\n"
              "        }\n"
              "        case 0x17: { /* 21F174 */\n"
              "            TerminalCommandRecord *source = battle_roster_lookup_actor(command[5]);\n"
              "            if (source == 0) goto advance_command;"},
             {"        case 0x20: /* 21F1C4 */\n"
              "            if (g_battle_command_stream->field_822 != 0) goto exit_checks;\n"
              "            goto advance_command;",
              "        case 0x20: /* 21F1C4 */\n"
              "            if (g_battle_command_stream->field_822 != 0) {\n"
              "                g_battle_command_stream->elapsed = command[2];\n"
              "                goto exit_checks;\n"
              "            }\n"
              "            lc_strike_end();\n"
              "            goto advance_command;"},
             {"        record = battle_roster_lookup_actor(command[3]);\n"
              "        waitLimit = command[1];",
              "        record = battle_roster_lookup_actor(command[3]);\n"
              "        if (record == 0) goto advance_command;\n"
              "        waitLimit = command[1];"},
             {"            for (index = 0; index < 3u; index++) battle_pose_reset_state(&record->primary_children[index]->pose.panel, 0);",
              "            for (index = 0; index < 3u; index++)\n"
              "                if (record->primary_children[index] != 0)\n"
              "                    battle_pose_reset_state(&record->primary_children[index]->pose.panel, 0);"},
             {"            battle_show_attack_name_panel(effect, side);",
              "            lc_attack_caption_name(battle_effect_id_to_attack_id(record->byteA7) & 255, side);"},
             {"        case 0x1F: { /* 220C18 */\n"
              "            for (i = 7; i >= 0; i--)",
              "        case 0x1F: { /* 220C18 */\n"
              "            if (lc_strike_result(record, g_battle_command_stream->cursor)) break;\n"
              "            for (i = 7; i >= 0; i--)"}});
    }

    // Dedicated non-blocking physical visual opcode 0x42 in battle command stream helpers
    // (composes cleanly whether Zero-SMC High Attack is enabled or disabled, and fixes
    // retail cmd_size length-byte encoding when preceding 0x1E delay pads are emitted).
    {
        const QString streamUnit =
            "src/battle/loader_00213b10/battle_command_stream_and_stat_modifiers.c";
        addAtkTransform(
            composer, "builtin:attacks:stream_0x42_next", streamUnit, "battle_command_next_offset",
            {{"if (type == 0x16) {", "if (type == 0x16 || type == 0x42) {"}});
        addAtkTransform(
            composer, "builtin:attacks:stream_0x42_at_time", streamUnit,
            "battle_command_offset_at_time",
            {{"        case 0x16:\n"
              "            cursor += context->commands[cursor + 3] + 4;",
              "        case 0x16:\n"
              "        case 0x42:\n"
              "            cursor += context->commands[cursor + 3] + 4;"}});
        addAtkTransform(
            composer, "builtin:attacks:stream_0x42_insert", streamUnit, "func_0021CBC4",
            {{"    u32 cmd_size;", "    u32 cmd_size;\n    u32 lc_raw_cmd_size;"},
             {"    case 0x16:\n"
              "        /*\n"
              "         * For 0x16 reserve",
              "    case 0x16:\n"
              "    case 0x42:\n"
              "        /*\n"
              "         * For 0x16 reserve"},
             {"    fits_single_delay = delay_rem < 0xFF;",
              "    lc_raw_cmd_size = cmd_size;\n"
              "    fits_single_delay = delay_rem < 0xFF;"},
             {"    case 0x16:\n"
              "        /* This size uses the whole reservation, including any preceding delay records. */\n"
              "        stream_entries[write_offset++] = cmd_size - 4;",
              "    case 0x16:\n"
              "    case 0x42:\n"
              "        stream_entries[write_offset++] = lc_raw_cmd_size - 4;"}});
        addAtkTransform(
            composer, "builtin:attacks:stream_0x42_remove", streamUnit, "func_0021D374",
            {{"    case 0x16:", "    case 0x16:\n    case 0x42:"}});
        const QString phasesUnit =
            "src/battle/loader_00213b10/battle_phases_menu_and_recruitment.c";
        addAtkTransform(
            composer, "builtin:attacks:phases_0x42_skip", phasesUnit, "func_002159D0",
            {{"            case 0x16:\n"
              "                /*\n"
              "                 * Type 0x16 counts bytes after its four byte header. Type 0x38",
              "            case 0x16:\n"
              "            case 0x42:\n"
              "                /*\n"
              "                 * Type 0x16 counts bytes after its four byte header. Type 0x38"}});
    }

    {
        const QString unit = "src/battle/loader_00213b10/battle_effect_pool_and_animations.c";
        addAtkTransform(
            composer, "builtin:attacks:log_draw_wrap", unit, {},
            {{"#include \"game/battle_roster_types.h\"",
              QByteArray("#include \"game/battle_roster_types.h\"\n") + kCaptionStateDecl},
             {"void battle_effect_draw_attack_label(u8 *effect, s32 x, s32 y)",
              "void battle_effect_draw_attack_label(u8 *effect, s32 x, s32 y);\n"
              "static void lc_orig_battle_effect_draw_attack_label(u8 *effect, s32 x, s32 y)"}});
        addAtkAppendix(
            composer, "builtin:attacks:log_draw_impl", unit, R"(
void battle_effect_draw_attack_label(u8 *effect, s32 x, s32 y) {
    u32 prev = lc_caption_state.active;
    lc_caption_state.active = (u32)effect[0x27] + 1U;
    lc_orig_battle_effect_draw_attack_label(effect, x, y);
    lc_caption_state.active = prev;
}
)");
    }

    {
        const QString unit = "src/battle/loader_00213b10/battle_strike_contact.c";
        addAtkTransform(
            composer, "builtin:attacks:strike_contact_wrap", unit, {},
            {{"void battle_consume_strike_contact(s16 actor_index, s32 argument)",
              "void battle_consume_strike_contact(s16 actor_index, s32 argument);\n"
              "static void lc_orig_battle_consume_strike_contact(s16 actor_index, s32 argument)"}});

        QByteArray strikes = readAtkFile("attack-strikes.c");
        replaceRequired(strikes, "#include \"battle-state.h\"",
                        "#define stream_tail() g_battle_command_stream\n"
                        "typedef struct { s32 screen_x, screen_y, timer;\n"
                        "  u8 byteA4, byteA5, byteA6, byteA7, byteA8, byteA9, byteAA, byteAB;\n"
                        "  u32 results[9]; u8 queued, reload;\n"
                        "  u8 sources[12], targets[12], flags[12]; } ActorPlayback;\n"
                        "static inline ActorPlayback *playback(BattleRosterRecord *actor) { return (ActorPlayback *)actor->unknown98; }\n"
                        "extern u32 battle_command_next_offset(u32);",
                        "strikes:hdr");
        replaceRequired(strikes, "extern const u32 lc_round_mode_call;", "", "strikes:rm_decl");
        replaceRequired(strikes,
                        "int battle_present_secondary_status(BattleRosterRecord *, int, int);",
                        "", "strikes:status_decl");
        replaceRequired(strikes, "void lc_original_visual_impact(int, int);", "", "strikes:orig_decl");
        replaceRequired(strikes, "u32 battle_command_next_offset(u32);", "", "strikes:next_decl");
        replaceRequired(strikes,
                        "int lc_strike_round_mode(void) {\n"
                        "    /* Keep the authenticated round-mode call in the original owner as the\n"
                        "     * compatibility indirection. Custom encounter export can replace that\n"
                        "     * call; the battle entry hook leaves the rest of the owner intact. */\n"
                        "    u32 region = ((u32)&lc_round_mode_call + 4) & 0xf0000000u;\n"
                        "    u32 target = region | ((lc_round_mode_call & 0x03ffffffu) << 2);\n"
                        "    return ((int (*)(void))target)();\n"
                        "}",
                        "", "strikes:rm_fn");
        replaceRequired(strikes,
                        "battle_present_secondary_status(actor, prior, stream->commands[offset + 9]);",
                        "func_00222E50((u8 *)actor, (s32)prior, (u8)stream->commands[offset + 9]);", "strikes:status_call");
        replaceRequired(strikes,
                        "lc_original_visual_impact(id, kind);",
                        "lc_orig_battle_consume_strike_contact((s16)id, kind);", "strikes:orig_call");
        replaceRequired(strikes,
                        "void lc_attack_visual_impact(int id, int kind) {",
                        "void battle_consume_strike_contact(s16 id_in, s32 kind) {\n    int id = id_in;",
                        "strikes:entry");
        addAtkAppendix(composer, "builtin:attacks:strike_contact_impl", unit, strikes);
    }

    // =========================================================================
    // F. slab:resource-loader-0022a280:
    //    battle_attack_amount.c (#01, #55), battle_action_targets_and_effects.c (#06),
    //    battle_roster_rules_and_modifiers.c (#07, #08),
    //    battle_turn_resolution.c (#04, #05, #09, #10, #11, #12, #13, #14 + attack-runtime.c)
    // =========================================================================
    {
        const QString unit = "src/battle/loader_0022a280/battle_attack_amount.c";
        addAtkTransform(
            composer, "builtin:attacks:amount_wraps", unit, {},
            {{"#include \"game/equipment_data.h\"",
              QByteArray("#include \"game/equipment_data.h\"\n") + kAttackSettingsDecl +
                  "extern int lc_effective_action(BattleRosterRecord *);\n"
                  "extern int lc_amount_override(BattleRosterRecord *, int);\n"},
             {"int battle_compute_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target, float power,\n"
              "                                 int secondary, int fixed_amount, int flags)",
              "int battle_compute_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target, float power,\n"
              "                                 int secondary, int fixed_amount, int flags);\n"
              "static int lc_orig_battle_compute_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target, float power,\n"
              "                                 int secondary, int fixed_amount, int flags)"},
             {"int battle_resolve_single_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target,\n"
              "                                        int secondary, int fixed_amount, int flags)",
              "int battle_resolve_single_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target,\n"
              "                                        int secondary, int fixed_amount, int flags);\n"
              "static int lc_orig_battle_resolve_single_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target,\n"
              "                                        int secondary, int fixed_amount, int flags)"}});
        addAtkAppendix(
            composer, "builtin:attacks:amount_impl", unit, R"(
static int lc_amt_scaled_kind(BattleRosterRecord *source) {
    int scaling;
    if (!source) return -1;
    scaling = lc_attack_settings[lc_effective_action(source)].scaling;
    if (scaling == 1) return 0;
    if (scaling == 2) return 3;
    if (scaling == 3) return 4;
    return -1;
}
int battle_compute_attack_amount(BattleRosterRecord *source, BattleRosterRecord *target, float power,
                                 int secondary, int supplied, int flags) {
    int action, percent, prior, result, scaled;
    u8 priorKind = 0;
    prior = source ? source->action_id : 0;
    scaled = (secondary == 0 && source != 0) ? lc_amt_scaled_kind(source) : -1;
    if (secondary == 0 && source != 0) {
        action = lc_effective_action(source);
        percent = lc_attack_settings[action].percent;
        if (percent != 100)
            power = (power * (float)percent) / 100.0f;
        if (lc_amount_override(source, action))
            source->action_id = action;
        if (scaled >= 0) {
            priorKind = source->action_kind;
            source->action_kind = (u8)scaled;
        }
    }
    result = lc_orig_battle_compute_attack_amount(source, target, power, secondary, supplied, flags);
    if (source) {
        source->action_id = prior;
        if (scaled >= 0)
            source->action_kind = priorKind;
    }
    return result;
}
int battle_resolve_single_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target,
                                        int secondary, int fixed_amount, int flags) {
    int scaled = (secondary == 0 && actor != 0) ? lc_amt_scaled_kind(actor) : -1;
    u8 priorKind = 0;
    int result;
    if (scaled >= 0) {
        priorKind = actor->action_kind;
        actor->action_kind = (u8)scaled;
    }
    result = lc_orig_battle_resolve_single_attack_amount(actor, target, secondary, fixed_amount, flags);
    if (scaled >= 0)
        actor->action_kind = priorKind;
    return result;
}
)");
    }

    {
        const QString unit = "src/battle/loader_0022a280/battle_action_targets_and_effects.c";
        addAtkTransform(
            composer, "builtin:attacks:targets_wrap", unit, {},
            {{"#include \"game/battle_position_lookup.h\"",
              "#include \"game/battle_position_lookup.h\"\n"
              "extern void lc_attack_retarget_packet(void *, int, void *, int);"},
             {"void battle_build_action_target_packet(BattleDispatchDescriptor *packet, u8 action, BattleRosterRecord *actor)",
              "void battle_build_action_target_packet(BattleDispatchDescriptor *packet, u8 action, BattleRosterRecord *actor);\n"
              "static void lc_orig_battle_build_action_target_packet(BattleDispatchDescriptor *packet, u8 action, BattleRosterRecord *actor)"}});
        addAtkAppendix(
            composer, "builtin:attacks:targets_impl", unit, R"(
void battle_build_action_target_packet(BattleDispatchDescriptor *packet, u8 action, BattleRosterRecord *actor) {
    lc_orig_battle_build_action_target_packet(packet, action, actor);
    lc_attack_retarget_packet(packet, action, actor, 0);
}
void lc_orig_battle_build_action_target_packet_pub(BattleDispatchDescriptor *packet, u8 action, BattleRosterRecord *actor) {
    lc_orig_battle_build_action_target_packet(packet, action, actor);
}
)");
    }

    {
        const QString unit = "src/battle/loader_0022a280/battle_roster_rules_and_modifiers.c";
        addAtkTransform(
            composer, "builtin:attacks:anchors_wraps", unit, {},
            {{"#include \"game/battle_clash.h\"",
              "#include \"game/battle_clash.h\"\n"
              "typedef struct LcAnchorCtx { void *source; s32 action, forced; } LcAnchorCtx;\n"
              "extern LcAnchorCtx lc_attack_scratch;"},
             {"int battle_select_front_row_first_target_index(BattleRosterRecord *actor)",
              "int battle_select_front_row_first_target_index(BattleRosterRecord *actor);\n"
              "static int lc_orig_battle_select_front_row_first_target_index(BattleRosterRecord *actor)"},
             {"int battle_select_kind_1_target_index(BattleRosterRecord *actor)",
              "int battle_select_kind_1_target_index(BattleRosterRecord *actor);\n"
              "static int lc_orig_battle_select_kind_1_target_index(BattleRosterRecord *actor)"}});
        addAtkAppendix(
            composer, "builtin:attacks:anchors_impl", unit, R"(
int battle_select_front_row_first_target_index(BattleRosterRecord *actor) {
    if (lc_attack_scratch.source == actor && lc_attack_scratch.forced >= 0)
        return lc_attack_scratch.forced;
    return lc_orig_battle_select_front_row_first_target_index(actor);
}
int battle_select_kind_1_target_index(BattleRosterRecord *actor) {
    if (lc_attack_scratch.source == actor && lc_attack_scratch.forced >= 0)
        return lc_attack_scratch.forced;
    return lc_orig_battle_select_kind_1_target_index(actor);
}
int lc_orig_front_row_anchor_pub(BattleRosterRecord *actor) {
    return lc_orig_battle_select_front_row_first_target_index(actor);
}
int lc_orig_ranged_anchor_pub(BattleRosterRecord *actor) {
    return lc_orig_battle_select_kind_1_target_index(actor);
}
)");
    }

    // battle_turn_resolution.c (#04, #05, #09, #10, #11, #12, #13, #14 + attack-runtime.c + optional attack-group-*.c)
    {
        const QString unit = "src/battle/loader_0022a280/battle_turn_resolution.c";

        QByteArray topDecls = R"(
#include "game/loader_scene.h"
#define stream_tail() g_battle_command_stream
#define scene_tail() g_battle_scene_context
typedef struct LcAtkSchedule { u8 reserved[4]; s32 minimum_time; } LcAtkSchedule;
static inline LcAtkSchedule *attack_schedule(void) { return (LcAtkSchedule *)&g_battle_command_stream->remaining; }
typedef struct LcAtkTiming { s32 effect_id; s32 duration[3]; s32 recovery; } LcAtkTiming;
static inline LcAtkTiming *attack_timing(BattleRosterRecord *actor) { return (LcAtkTiming *)actor->unknown80; }
static inline s32 *attack_target(BattleRosterRecord *actor) { return (s32 *)actor->target_actor_index_bytes; }
typedef struct LcAtkChoice { u16 source, replacement; } LcAtkChoice;
typedef struct LcAtkMap { u8 signature[8]; u16 count; u8 reserved[6]; LcAtkChoice choices[1]; } LcAtkMap;
typedef struct LcAtkPhysicalGroup { int pass, impact, poseCount, poseAt, poses[2]; } LcAtkPhysicalGroup;
typedef struct LcAtkContext {
    BattleRosterRecord *source;
    s32 action, forced, total, last, initialHP, initialMaxHP, hit, time, synthetic;
    BattleRosterRecord *target;
    s32 targetHP;
    LcAtkPhysicalGroup *group;
    int repeatVisual, resultStarted;
} LcAtkContext;
typedef struct LcAtkScratch {
    LcAtkContext context;
    u32 reserved;
    void *config;
    u8 *source, *targets, *extra;
    u32 repeat, donor;
} LcAtkScratch;
extern LcAtkScratch lc_attack_scratch;
typedef struct LcAtkSettings {
    u8 behavior, animation, pattern, side;
    u16 mask, percent;
    u8 status, condition, chance, after, basis, shared;
    u16 after_percent;
    u8 reserved[5], visual, strikes, scaling;
    void *effect;
    const LcAtkMap *map;
} LcAtkSettings;
typedef struct LcAtkPacket {
    u8 header[9], reserved[3];
    s32 count, ids[20];
    u16 halfwords[20];
    u8 primary[20], bytes[20];
    s16 values[20];
    u8 secondary[20], padding[4];
} LcAtkPacket;
typedef struct LcAtkPoseRule { u8 action, class_id, flags, delay; } LcAtkPoseRule;
typedef struct LcAtkResPtrs { BattleRosterRecord *values[3]; } LcAtkResPtrs;
typedef struct LcAtkStateBlock { int words[4]; } LcAtkStateBlock;
typedef struct LcAtkResRecord { u8 bytes[5]; } LcAtkResRecord;
typedef union LcAtkResTail {
    int words[66];
    struct {
        int evaluator[6];
        int selectedTimes[3];
        u8 unknown24[4];
        u8 mode;
        u8 unknown29[7];
        LcAtkResPtrs temporaryList;
        u8 unknown3C[4];
        int out0, out1, out2, out3;
        u8 modifier;
        u8 unknown51[7];
        int selectedIds[4];
        int ids[20];
        int flags[20];
    } fields;
} LcAtkResTail;
typedef struct LcAtkResScratch {
    u8 raw[3], unknown03[5];
    LcAtkResPtrs selectedList;
    u8 unknown14[4];
    LcAtkResRecord records[3];
    u8 unknown27;
    LcAtkPacket descriptor;
    union {
        LcAtkStateBlock blocks[5];
        Func001F0E64Record record;
        Func001F197CState evaluator;
    } copiedState;
    LcAtkResTail tail;
} LcAtkResScratch;
typedef struct LcAtkDispLists {
    u8 modifier, unknown01[7];
    int single[2], ids[20], flags[20];
} LcAtkDispLists;
typedef struct LcAtkRecord { const char *name; u8 category, element, field_06[10]; } LcAtkRecord;
typedef LcAtkRecord AttackRecord;
typedef LcAtkTiming AttackTiming;
extern const AttackRecord g_attack_table[];
extern const LcAtkSettings lc_attack_settings[];
extern const LcAtkRecord lc_attack_records[];
extern void lc_orig_battle_build_action_target_packet_pub(BattleDispatchDescriptor *, u8, BattleRosterRecord *);
extern int lc_orig_front_row_anchor_pub(BattleRosterRecord *);
extern int lc_orig_ranged_anchor_pub(BattleRosterRecord *);
int lc_effective_action(BattleRosterRecord *);
int lc_amount_override(BattleRosterRecord *, int);
const LcAtkSettings *lc_rules(BattleRosterRecord *);
int lc_behavior(int);
int lc_animation_id(int);
int lc_attack_name_token(BattleRosterRecord *, int);
int lc_attack_template_choice(int, int);
int lc_attack_resolved_kind(int);
void lc_attack_begin(BattleRosterRecord *);
void lc_attack_spell_begin(BattleRosterRecord *);
void lc_attack_group_begin(BattleRosterRecord *, int);
void lc_attack_pedra_begin(BattleRosterRecord *);
void lc_attack_expand_packet(LcAtkPacket *);
void lc_attack_calculate(LcAtkPacket *, BattleRosterRecord *, BattleRosterRecord *, BattleRosterRecord *);
void lc_attack_retarget_packet(void *, int, BattleRosterRecord *, int);
void lc_attack_retarget(void *, int, BattleRosterRecord *);
void lc_attack_expanded_targets(LcAtkPacket *, u8, BattleRosterRecord *);
void lc_attack_spell_visual_targets(int, int *, int *);
void lc_attack_visual_targets(int, int *, int *);
void lc_attack_target_begin(BattleRosterRecord *);
void lc_attack_result_event(int, int, BattleRosterRecord *, int, int, int, int, int, int);
int lc_attack_status(BattleRosterRecord *, int, int);
void lc_attack_record(BattleRosterRecord *, BattleRosterRecord *, int, int, int, int);
void lc_attack_finish(BattleRosterRecord *, int);
int lc_attack_visual_program(int, int);
)";

        addAtkTransform(
            composer, "builtin:attacks:turn_res_wraps", unit, {},
            {{"#include \"game/loader_scene.h\"", topDecls},
             {"static void battle_actor_schedule_damage(void *record, s32 offset, s32 time, s32 amount, s32 parameter, u8 flags,\n"
              "    s32 mode, s32 adjust)",
              "static void battle_actor_schedule_damage(void *record, s32 offset, s32 time, s32 amount, s32 parameter, u8 flags,\n"
              "    s32 mode, s32 adjust);\n"
              "static void lc_orig_battle_actor_schedule_damage(void *record, s32 offset, s32 time, s32 amount, s32 parameter, u8 flags,\n"
              "    s32 mode, s32 adjust)"},
             {"s32 battle_actor_resolve_approach_attack(BattleRosterRecord *source, s32 *outWord)",
              "s32 battle_actor_resolve_approach_attack(BattleRosterRecord *source, s32 *outWord);\n"
              "static s32 lc_orig_battle_actor_resolve_approach_attack(BattleRosterRecord *source, s32 *outWord)"},
             {"static s32 func_0022BFF8(void *record, s32 *out_time)",
              "static s32 func_0022BFF8(void *record, s32 *out_time);\n"
              "static s32 lc_orig_func_0022BFF8(void *record, s32 *out_time)"},
             {"static s32 func_0022C78C(void *record, s32 *out_time)",
              "static s32 func_0022C78C(void *record, s32 *out_time);\n"
              "static s32 lc_orig_func_0022C78C(void *record, s32 *out_time)"}});

        // #04 func_0022EF50: direct anchored edits (composes cleanly with or without Bugfix 2.17)
        QVector<ShiftableAnchoredEdit> selectEdits{
            {"        switch ((u32)(initial_code - 0x31)) {",
             "        switch ((u32)(lc_behavior(initial_code) - 0x31)) {"},
            {"                other_record = battle_roster_lookup_actor(preselected);\n"
             "                selected_code = 0x39;",
             "                other_record = battle_roster_lookup_actor(preselected);\n"
             "                selected_code = lc_attack_template_choice(initial_code, 0x39);"},
            {"                ((BattleRosterRecord *)record)->action_id = 0x39;\n"
             "                score_39 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);\n"
             "                ((BattleRosterRecord *)record)->action_id = 0x41;\n"
             "                score_41 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);\n"
             "                ((BattleRosterRecord *)record)->action_id = 0x49;\n"
             "                score_49 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);\n"
             "                ((BattleRosterRecord *)record)->action_id = 0x51;\n"
             "                score_51 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);\n"
             "                ((BattleRosterRecord *)record)->action_id = 0x5D;\n"
             "                score_5d = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);",
             "                ((BattleRosterRecord *)record)->action_id = lc_attack_template_choice(initial_code, 0x39);\n"
             "                ((BattleRosterRecord *)record)->action_kind = lc_attack_resolved_kind(((BattleRosterRecord *)record)->action_id);\n"
             "                score_39 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);\n"
             "                ((BattleRosterRecord *)record)->action_id = lc_attack_template_choice(initial_code, 0x41);\n"
             "                ((BattleRosterRecord *)record)->action_kind = lc_attack_resolved_kind(((BattleRosterRecord *)record)->action_id);\n"
             "                score_41 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);\n"
             "                ((BattleRosterRecord *)record)->action_id = lc_attack_template_choice(initial_code, 0x49);\n"
             "                ((BattleRosterRecord *)record)->action_kind = lc_attack_resolved_kind(((BattleRosterRecord *)record)->action_id);\n"
             "                score_49 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);\n"
             "                ((BattleRosterRecord *)record)->action_id = lc_attack_template_choice(initial_code, 0x51);\n"
             "                ((BattleRosterRecord *)record)->action_kind = lc_attack_resolved_kind(((BattleRosterRecord *)record)->action_id);\n"
             "                score_51 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);\n"
             "                ((BattleRosterRecord *)record)->action_id = lc_attack_template_choice(initial_code, 0x5D);\n"
             "                ((BattleRosterRecord *)record)->action_kind = lc_attack_resolved_kind(((BattleRosterRecord *)record)->action_id);\n"
             "                score_5d = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);"},
            {"                    ((score_39 >= score_51) & (score_39 >= score_5d))) {\n"
             "                    selected_code = 0x39;",
             "                    ((score_39 >= score_51) & (score_39 >= score_5d))) {\n"
             "                    selected_code = lc_attack_template_choice(initial_code, 0x39);"},
            {"                        chosen_code = 0x41;",
             "                        chosen_code = lc_attack_template_choice(initial_code, 0x41);"},
            {"                        chosen_code = 0x49;",
             "                        chosen_code = lc_attack_template_choice(initial_code, 0x49);"},
            {"                            selected_code = 0x51;",
             "                            selected_code = lc_attack_template_choice(initial_code, 0x51);"},
            {"                            selected_code = 0x5D;",
             "                            selected_code = lc_attack_template_choice(initial_code, 0x5D);"},
            {"            if (initial_code == 0x91) {",
             "            if (lc_behavior(initial_code) == 0x91) {"},
            {"                selected_code = table_code;",
             "                selected_code = lc_attack_template_choice(initial_code, table_code);"},
            {"        *(s32 *)((u8 *)record + 0x7C) = (s32)selected_code;",
             "        ((BattleRosterRecord *)record)->action_kind = lc_attack_resolved_kind(selected_code);\n"
             "        *(s32 *)((u8 *)record + 0x7C) = (s32)selected_code;"}};
        if (!bf217) {
            selectEdits[1] = {"            other_record = battle_roster_lookup_actor(battle_select_rear_row_first_target_index(record));\n"
                              "            selected_code = 0x39;",
                              "            other_record = battle_roster_lookup_actor(battle_select_rear_row_first_target_index(record));\n"
                              "            selected_code = lc_attack_template_choice(initial_code, 0x39);"};
        }
        addAtkTransform(composer, "builtin:attacks:select_hooks", unit, "func_0022EF50", std::move(selectEdits));

        // #05 func_0022D14C (attack-generic.c)
        {
            QByteArray gen = extractFunctionBody(readAtkFile("attack-generic.c"),
                                                 "s32 lc_attack_generic(BattleRosterRecord *source, s32 *arg1)");
            gen.replace("arg1", "out_time");
            gen.replace("AttackPacket", "LcAtkPacket");
            gen.replace("AttackPoseRule", "LcAtkPoseRule");
            gen.replace("g_attack_pose_rules", "((const LcAtkPoseRule *)D_801D073C)");
            if (bf29) {
                replaceRequired(gen,
                                "if (coords.value == 3) {\n                                    var_s0_965 = 0;",
                                "if (var_s1_844 != 0 && coords.value == 3) {\n                                    var_s0_965 = 0;",
                                "gen:bf29");
            }
            if (bf53) {
                replaceRequired(gen,
                                "target->hp =\n"
                                "                                (u16)(target->hp + battle_actor_limit_hp_gain(target, sp1BC));\n"
                                "                            func_0022B06C(target, &coords.value);",
                                "target->hp =\n"
                                "                                (u16)(target->hp + battle_actor_limit_hp_gain(target, sp1BC));\n"
                                "                            if (var_s1_844 != 0) {\n"
                                "                                func_0022B06C(target, &coords.value);\n"
                                "                            } else {\n"
                                "                                coords.value = 0;\n"
                                "                            }",
                                "gen:bf53");
            }
            addAtkBodyReplace(composer, "builtin:attacks:generic_body", unit, "func_0022D14C", gen);
        }

        // #13 battle_try_resolve_combined_row_attack (attack-combined.c)
        {
            QByteArray comb = extractFunctionBody(readAtkFile("attack-combined.c"),
                                                  "int lc_attack_combined(BattleResolutionRecord *input, int *outTime)");
            comb.replace("AttackPacket", "LcAtkPacket");
            comb.replace("ResolutionScratch", "LcAtkResScratch");
            comb.replace("ResolutionPointers", "LcAtkResPtrs");
            comb.replace("ResolutionRecord", "LcAtkResRecord");
            comb.replace("ResolutionTail", "LcAtkResTail");
            comb.replace("StateBlock", "LcAtkStateBlock");
            comb.replace("= D_801F6C74;", "= *(const LcAtkResPtrs *)&D_801F6C74;");
            if (bf24) {
                replaceRequired(comb,
                                "            local.selectedList.values[0] = local.selectedList.values[1];\n"
                                "            local.selectedList.values[1] = local.selectedList.values[2];\n"
                                "        }\n"
                                "    }",
                                "            local.selectedList.values[0] = local.selectedList.values[1];\n"
                                "            local.selectedList.values[1] = local.selectedList.values[2];\n"
                                "        }\n"
                                "        if (selectedCount == 2)\n"
                                "            local.selectedList.values[2] = 0;\n"
                                "    }",
                                "comb:bf24");
            }
            if (bf26) {
                replaceRequired(comb,
                                "                object->battle_flags |= 16;\n"
                                "                if (secondary != 0)",
                                "                object->battle_flags |= 16;\n"
                                "                func_0021D7CC(object);\n"
                                "                if (secondary != 0)",
                                "comb:bf26");
            }
            if (bf217) {
                replaceRequired(comb,
                                "                if (battle_effect_id_is_32_to_35_or_103(attack_timing(first_actor)->effect_id) != 0)\n"
                                "                    (*attack_target(first_actor)) =\n"
                                "                        battle_select_target_by_recoverable_hp_ratio(first_actor);\n"
                                "                else\n"
                                "                    (*attack_target(first_actor)) = battle_select_rear_row_first_target_index(\n"
                                "                        (BattleRosterRecord *)first_actor);",
                                "                if (battle_effect_id_is_32_to_35_or_103(attack_timing(first_actor)->effect_id) != 0)\n"
                                "                    (*attack_target(first_actor)) =\n"
                                "                        battle_select_target_by_recoverable_hp_ratio(first_actor);\n"
                                "                else if ((u32)((*attack_target(first_actor)) - 0x100) < 20U)\n"
                                "                    (*attack_target(first_actor)) -= 0x100;\n"
                                "                else\n"
                                "                    (*attack_target(first_actor)) = battle_select_rear_row_first_target_index(\n"
                                "                        (BattleRosterRecord *)first_actor);",
                                "comb:bf217");
            }
            addAtkBodyReplace(composer, "builtin:attacks:combined_body", unit,
                              "battle_try_resolve_combined_row_attack", comb);
        }

        // #14 func_00232458 (attack-pedra.c)
        {
            QByteArray pedra = extractFunctionBody(readAtkFile("attack-pedra.c"),
                                                   "int lc_attack_pedra(u8 *input, int *outTime)");
            pedra.replace("AttackPacket", "LcAtkPacket");
            pedra.replace("DispatchLists", "LcAtkDispLists");
            if (bf53) {
                replaceRequired(pedra,
                                "                if (secondary != 0)\n"
                                "                    func_0022B06C(actor, &lists.modifier);",
                                "                if (secondary != 0)\n"
                                "                    func_0022B06C(actor, &lists.modifier);\n"
                                "                else\n"
                                "                    lists.modifier = 0;",
                                "pedra:bf53");
            }
            addAtkBodyReplace(composer, "builtin:attacks:pedra_body", unit, "func_00232458", pedra);
        }

        // Attack runtime helpers + #09/#10/#11/#12 wrappers (+ optional shared-physical group functions)
        QByteArray rt = readAtkFile("attack-runtime.c");
        const qsizetype bodyStart = rt.indexOf("int lc_attack_visual_program(");
        if (bodyStart < 0)
            throw Error("Missing lc_attack_visual_program in attack-runtime.c");
        rt = rt.mid(bodyStart);
        // Strip duplicate extern decls already provided by battle_turn_resolution.c
        for (const char *line : {
                 "void *battle_roster_lookup_actor(u32);\n",
                 "int battle_roster_find_actor_index(void *);\n",
                 "void func_0022B06C(void *, u8 *);\n",
                 "void func_0022A7B8(void *, int, int, int, int, int);\n",
                 "void battle_command_insert_actor_only(int, int, void *);\n",
                 "void battle_command_insert_1_payload_word(int, int, void *, int);\n",
                 "void battle_command_insert_2_payload_words(int, int, void *, int, int);\n",
                 "void battle_command_insert_3_payload_words(int, int, void *, int, int, int);\n",
                 "void battle_command_insert_4_payload_words(int, int, void *, int, void *, void *, void *);\n",
                 "void battle_command_insert_6_payload_words(int, int, void *, int, int, int, int, int, int);\n",
                 "int battle_evaluate_playback_length(void *, int, int *);\n",
                 "u32 rand(void);\n",
                 "int func_00022e60(void);\n",
                 "int lc_original_melee(void *, int *);\n",
                 "int lc_original_ranged(void *, int *);\n",
                 "int lc_original_alternate(void *, int *);\n",
                 "int lc_original_anchor(void *);\n",
                 "int lc_original_ranged_anchor(void *);\n",
                 "void lc_original_hit(void *, int, int, int, int, u8, int, int);\n",
                 "void lc_original_targets(void *, u8, void *);\n",
                 "int lc_original_animation(int, int, int, int);\n",
                 "u8 lc_original_resolve(u8 *, int, int, int, u8, u16, u16, u16, u16);\n",
                 "u8 lc_original_spell_action(u8);\n",
                 "extern int (*lc_attack_group_functions[])(void *, int *);\n",
                 "int lc_attack_animation(int, int, int, int);\n"}) {
            rt.replace(line, "");
        }
        // Remove wrappers now hosted in their own scopes (ovl_10, 00040e80, battle_action_targets, battle_roster_rules)
        auto removeFn = [&](const QByteArray &sig) {
            const qsizetype s = rt.indexOf(sig);
            if (s < 0)
                throw Error("Missing function to strip in attack-runtime.c: " + QString::fromLatin1(sig));
            const QByteArray body = extractFunctionBody(rt, sig);
            const qsizetype end = rt.indexOf(body, s) + body.size();
            rt.remove(s, end - s);
        };
        removeFn("u8 lc_attack_spell_action(u8 token)");
        removeFn("int lc_attack_animation(int source, int owner, int action, int mode)");
        removeFn("u8 lc_attack_resolve(u8 *out, int source, int owner, int action, u8 element, u16 a, u16 b, u16 c,");
        removeFn("void lc_attack_targets(void *packet, u8 action, BattleRosterRecord *source)");
        removeFn("int lc_attack_anchor(BattleRosterRecord *source)");
        removeFn("int lc_attack_ranged_anchor(BattleRosterRecord *source)");

        // Rename types and bind original/grouped callees directly in battle_turn_resolution.c
        rt.replace("AttackSettings", "LcAtkSettings");
        rt.replace("AttackPacket", "LcAtkPacket");
        rt.replace("AttackMap", "LcAtkMap");
        rt.replace("PhysicalGroup", "LcAtkPhysicalGroup");
        rt.replace("lc_attack_animation(", "battle_art_get_action_pose_selector(");
        rt.replace("lc_original_targets(", "lc_orig_battle_build_action_target_packet_pub(");
        rt.replace("lc_original_anchor(", "lc_orig_front_row_anchor_pub(");
        rt.replace("lc_original_ranged_anchor(", "lc_orig_ranged_anchor_pub(");
        rt.replace("lc_original_hit(", "lc_orig_battle_actor_schedule_damage(");
        rt.replace("lc_original_melee(", "lc_orig_battle_actor_resolve_approach_attack(");
        rt.replace("lc_original_ranged(", "lc_orig_func_0022BFF8(");
        rt.replace("lc_original_alternate(", "lc_orig_func_0022C78C(");
        rt.replace("void lc_attack_hit(BattleRosterRecord *target, int offset, int time, int amount, int parameter,\n"
                   "                   u8 flags, int mode, int adjust) {",
                   "static void battle_actor_schedule_damage(void *target_v, s32 offset, s32 time, s32 amount, s32 parameter,\n"
                   "                   u8 flags, s32 mode, s32 adjust) {\n"
                   "    BattleRosterRecord *target = (BattleRosterRecord *)target_v;");
        rt.replace("int lc_attack_melee(BattleRosterRecord *source, int *time) {",
                   "s32 battle_actor_resolve_approach_attack(BattleRosterRecord *source, s32 *time) {");
        rt.replace("int lc_attack_ranged(BattleRosterRecord *source, int *time) {",
                   "static s32 func_0022BFF8(void *source_v, s32 *time) {\n"
                   "    BattleRosterRecord *source = (BattleRosterRecord *)source_v;");
        rt.replace("int lc_attack_alternate(BattleRosterRecord *source, int *time) {",
                   "static s32 func_0022C78C(void *source_v, s32 *time) {\n"
                   "    BattleRosterRecord *source = (BattleRosterRecord *)source_v;");
        // Fix lc_scaled_kind reference inside lc_attack_calculate
        rt.prepend(R"(
static int lc_scaled_kind(BattleRosterRecord *source) {
    int scaling;
    if (!source) return -1;
    scaling = lc_attack_settings[lc_effective_action(source)].scaling;
    if (scaling == 1) return 0;
    if (scaling == 2) return 3;
    if (scaling == 3) return 4;
    return -1;
}
)");
        if (bf24) {
            replaceRequired(rt,
                            "                if (highest < middle)\n"
                            "                    swap = highest;\n"
                            "                highest = middle;\n"
                            "                middle = swap;",
                            "                if (highest < middle) {\n"
                            "                    swap = highest;\n"
                            "                    highest = middle;\n"
                            "                    middle = swap;\n"
                            "                }",
                            "rt:bf24_a");
            replaceRequired(rt,
                            "            if (highest < middle)\n"
                            "                swap = highest;\n"
                            "            highest = middle;\n"
                            "            middle = swap;",
                            "            if (highest < middle) {\n"
                            "                swap = highest;\n"
                            "                highest = middle;\n"
                            "                middle = swap;\n"
                            "            }",
                            "rt:bf24_b");
        }
        if (options.attackSharedPhysical) {
            rt.prepend(
                "static s32 lc_group_melee(BattleRosterRecord *, s32 *);\n"
                "static s32 lc_group_ranged(BattleRosterRecord *, s32 *);\n"
                "static s32 lc_group_alternate(BattleRosterRecord *, s32 *);\n");
            replaceRequired(rt,
                            "result |= lc_attack_group_functions[route](source, time);",
                            "result |= (route == 0 ? lc_group_melee(source, time) : route == 1 ? lc_group_ranged(source, time) : lc_group_alternate(source, time));",
                            "rt:group_dispatch");

            QByteArray gMelee = extractFunctionBody(
                readAtkFile("attack-group-melee.c"),
                "s32 lc_group_melee(BattleRosterRecord *sourceWords, s32 *outWord)");
            gMelee.replace("g_melee_power_factors", "D_801F68D0");
            gMelee.replace("LocalData", "LcAtkMeleeCopy");
            if (bf214) {
                replaceRequired(gMelee, "spE4 *= 2;",
                                "spE4 *= 2; if (spE4 > 9999) spE4 = 9999;", "gmelee:bf214");
            }
            if (bf29) {
                replaceRequired(gMelee,
                                "if (spBF == 2) {\n                spD7 = battle_find_triggered_class_change(temp_v0_169, 2);\n            }",
                                "if (spBF == 2) {\n                spD7 = battle_find_triggered_class_change(temp_v0_169, 2);\n            } else if ((equipment_get_inflict_flags(battle_actor_find_weapon(sourceWords) & 0xFFFF) & 0xFF) == 8) {\n                spD7 = battle_find_triggered_class_change(temp_v0_169, 0);\n            }",
                                "gmelee:bf29_a");
                replaceRequired(gMelee,
                                "temp_s3_301 = battle_compute_unblocked_weapon_inflict_mask(sourceWords, temp_v0_169);",
                                "temp_s3_301 = spD7 == 0 ? battle_compute_unblocked_weapon_inflict_mask(sourceWords, temp_v0_169) : 0;",
                                "gmelee:bf29_b");
            }
            if (bf421) {
                replaceRequired(gMelee,
                                "            temp_s3_301 += temp_s1_280;\n"
                                "            temp_a1_889 = temp_s0_856 + temp_s3_301;",
                                "            temp_a1_889 = temp_s0_856 + temp_s1_280;",
                                "gmelee:bf421");
            }

            QByteArray gRanged = extractFunctionBody(
                readAtkFile("attack-group-ranged.c"),
                "s32 lc_group_ranged(BattleRosterRecord *record, s32 *out_time)");
            if (bf214) {
                replaceRequired(gRanged, "value *= 2;",
                                "value *= 2; if (value > 9999) value = 9999;", "granged:bf214");
            }
            if (bf421) {
                replaceRequired(gRanged,
                                "offset = offset - ((battle_art_get_class_response_byte(record->primary_class_id.word,\n"
                                "                                                               record->secondary_class_id.word) &\n"
                                "                            0xFF)\n"
                                "                               ? 4\n"
                                "                               : 3);",
                                "offset = offset - (aux_value ? 4 : 3);", "granged:bf421");
            }

            QByteArray gAlt = extractFunctionBody(
                readAtkFile("attack-group-alternate.c"),
                "s32 lc_group_alternate(BattleRosterRecord *record, s32 *out_time)");
            if (bf214) {
                replaceRequired(gAlt, "check_value *= 2;",
                                "check_value *= 2; if (check_value > 9999) check_value = 9999;", "galt:bf214");
            }
            if (bf421) {
                replaceRequired(gAlt,
                                "        check_value += duration0;\n"
                                "        candidate_end_time = time4 + check_value;",
                                "        candidate_end_time = time4 + duration0;", "galt:bf421");
            }

            rt += "\ntypedef struct LcAtkMeleeCopy { union { ChildPose copy; Func001F0E64Record record; Func001F197CState evaluator; } state; s32 buffer[6]; } LcAtkMeleeCopy;\n";
            rt += "static s32 lc_group_melee(BattleRosterRecord *sourceWords, s32 *outWord) " + gMelee + "\n";
            rt += "static s32 lc_group_ranged(BattleRosterRecord *record, s32 *out_time) " + gRanged + "\n";
            rt += "static s32 lc_group_alternate(BattleRosterRecord *record, s32 *out_time) " + gAlt + "\n";
        } else {
            replaceRequired(rt,
                            "result |= lc_attack_group_functions[route](source, time);",
                            "result |= (route == 0 ? lc_orig_battle_actor_resolve_approach_attack(source, time) : route == 1 ? lc_orig_func_0022BFF8(source, time) : lc_orig_func_0022C78C(source, time));",
                            "rt:nogroup_dispatch");
        }
        addAtkAppendix(composer, "builtin:attacks:turn_res_runtime", unit, rt);
    }
}

} // namespace lordly
