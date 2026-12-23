#include "engine/high_attack.h"
#include "engine/attack_data.h"
#include "engine/custom_runtime.h"
#include "engine/capacity_placement.h"
#include "engine/shiftable_manifest.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/elf_linker.h"
#include <QJsonArray>
#include <QJsonDocument>
namespace lordly {
QJsonObject HighAttack::definition() {
    static const auto result =
        QJsonDocument::fromJson(readBuildFile(":/game/tools/high-attack.json")).object();
    if (result["version"] != 23 || result["sites"].toArray().size() != 8)
        throw Error("Invalid High Attack source catalog");
    return result;
}

QByteArray HighAttack::canonicalReferences(QByteArray bytes, quint32 start) {
    if (start != 0x2159d0 && start != 0x21ebbc) return bytes;
    for (const auto &value : definition()["sites"].toArray()) {
        const auto site = value.toObject();
        if (site["rom"].toInteger() != start) continue;
        if (sha256(bytes.left(entrySize)) == site["entrySha256"].toString().toLatin1())
            bytes.replace(0, entrySize, acceptedRomBytes(start, entrySize));
    }
    return bytes;
}

QByteArray HighAttack::zeroSmcBattleSceneHeader() {
    auto header = readBuildFile(":/game/accepted/library/include/game/battle_scene.h");
    const QByteArray oldStruct =
        "typedef struct BattleCommandStream {\n"
        "    u32 word_00;            /* +0x000 */\n"
        "    u32 elapsed;            /* +0x004 */\n"
        "    u32 time;               /* +0x008 */\n"
        "    u32 word_0C;            /* +0x00C */\n"
        "    u8 commands[0x800];     /* +0x010..+0x80F */\n"
        "    u32 cursor;             /* +0x810 */\n"
        "    s32 length;             /* +0x814 */\n"
        "    u8 wait;                /* +0x818 */\n"
        "    u8 wait_limit;          /* +0x819 */\n"
        "    u8 field_81A[6];        /* +0x81A..+0x81F */\n"
        "    u8 mode;                /* +0x820 */\n"
        "    u8 field_821;           /* +0x821 */\n"
        "    u8 field_822;           /* +0x822 */\n"
        "    u8 group;               /* +0x823 */\n"
        "    u8 remaining;           /* +0x824 */\n"
        "    u8 field_825[7];        /* +0x825..+0x82B */\n"
        "    u8 field_82C;           /* +0x82C */\n"
        "    u8 field_82D;           /* +0x82D */\n"
        "    u8 resolution_byte;     /* +0x82E */\n"
        "    u8 field_82F;           /* +0x82F */\n"
        "    u8 field_830[0x18];     /* +0x830..+0x847 */\n"
        "    u8 field_848[5];        /* +0x848..+0x84C */\n"
        "    u8 field_84D;           /* +0x84D */\n"
        "    u8 field_84E[2];        /* +0x84E..+0x84F */\n"
        "} BattleCommandStream;";
    const QByteArray newStruct =
        "typedef struct BattleCommandStream {\n"
        "    u32 word_00;            /* +0x000 */\n"
        "    u32 elapsed;            /* +0x004 */\n"
        "    u32 time;               /* +0x008 */\n"
        "    u32 word_0C;            /* +0x00C */\n"
        "    u32 cursor;             /* +0x010 */\n"
        "    s32 length;             /* +0x014 */\n"
        "    u8 wait;                /* +0x018 */\n"
        "    u8 wait_limit;          /* +0x019 */\n"
        "    u8 field_81A[6];        /* +0x01A..+0x01F */\n"
        "    u8 mode;                /* +0x020 */\n"
        "    u8 field_821;           /* +0x021 */\n"
        "    u8 field_822;           /* +0x022 */\n"
        "    u8 group;               /* +0x023 */\n"
        "    u8 remaining;           /* +0x024 */\n"
        "    u8 field_825[7];        /* +0x025..+0x02B */\n"
        "    u8 field_82C;           /* +0x02C */\n"
        "    u8 field_82D;           /* +0x02D */\n"
        "    u8 resolution_byte;     /* +0x02E */\n"
        "    u8 field_82F;           /* +0x02F */\n"
        "    u8 field_830[0x18];     /* +0x030..+0x047 */\n"
        "    u8 field_848[5];        /* +0x048..+0x04C */\n"
        "    u8 field_84D;           /* +0x04D */\n"
        "    u8 field_84E[2];        /* +0x04E..+0x04F */\n"
        "    u8 field_850[0x14];     /* +0x050..+0x063 (completes 25-byte SquadRecord at field_848) */\n"
        "    u8 commands[0x4000];    /* +0x064..+0x4063 (16 KiB / 8x in 4 MiB; 60 KiB / 30x at 0x80450000 in 8 MiB) */\n"
        "} BattleCommandStream;";
    const auto idx = header.indexOf(oldStruct);
    if (idx < 0)
        throw Error("Accepted battle_scene.h layout changed; cannot build Zero-SMC High Attack header");
    header.replace(idx, oldStruct.size(), newStruct);
    const QByteArray endGuard = "#endif";
    const auto endIdx = header.lastIndexOf(endGuard);
    if (endIdx < 0)
        throw Error("Accepted battle_scene.h missing include guard");
    header.insert(endIdx,
                  "extern void lc_alloc_battle_stream(void);\n"
                  "extern void lc_free_battle_stream(BattleSceneContext *ctx);\n"
                  "extern void lc_clear_battle_stream(BattleCommandStream *stream);\n\n");
    return header;
}

HighAttack HighAttack::load(const Rom &rom) {
    HighAttack result;
    try {
        rom.requireSupported();
        if (rom.revision()) throw Error("High Attack requires US revision zero");
        const auto attacks = AttackPlacement::read(rom);
        const auto custom = CustomPlacement::read(rom);
        const auto capacity = CapacityPlacement::read(rom);
        const auto canonical = capacity ? capacity->canonical(rom) : rom;
        const bool enabled = rom.bytes().mid(0x27a0000, 4) == "OBHS";
        const auto manifest = ShiftableManifest::read(rom);
        if (!enabled && manifest && manifest->highAttack.has_value()) {
            const bool active = *manifest->highAttack;
            result.installation_ = active ? Installation::Native : Installation::Retail;
            result.enabled_ = result.original_ = active;
            result.legacyV23_ = false;
            return result;
        }
        const bool shiftedBattle =
            manifest && (manifest->shiftedScopes.contains("slab:resource-loader-00213b10") ||
                         manifest->shiftedScopes.contains("slab:resource-loader-0022a280") ||
                         manifest->shiftedScopes.contains("ovl_10"));
        if (!enabled && shiftedBattle) {
            bool retailTail = true;
            for (const auto &v : definition()["sites"].toArray()) {
                const auto s = v.toObject();
                if (s["rom"].toInt() >= 0x2700000) {
                    const auto b = rom.bytes().mid(s["rom"].toInt(), s["size"].toInt());
                    retailTail &= sha256(b) == s["retailSha256"].toString().toLatin1();
                }
            }
            if (retailTail) {
                result.installation_ = Installation::Retail;
                result.enabled_ = result.original_ = false;
                result.legacyV23_ = false;
                return result;
            }
        }
        for (const auto &value : definition()["sites"].toArray()) {
            const auto site = value.toObject();
            const int at = site["rom"].toInt(), size = site["size"].toInt();
            auto bytes = canonical.bytes().mid(at, size);
            bool active = enabled;
            if (at == 0x21ebbc || at == 0x2159d0) {
                if (attacks && at == 0x21ebbc) {
                    bytes = attacks->canonicalOwner(rom, bytes, at);
                    active = false;
                }
                if (active) {
                    const auto original = canonicalReferences(bytes, at);
                    if (bytes == original) throw Error("Missing High Attack battle entry");
                    bytes = original;
                }
                active = false;
                if (custom) {
                    for (const auto &v : customCallerCatalog()["owners"].toArray()) {
                        const auto caller = v.toObject();
                        if (caller["start"].toInt() != at) continue;
                        if (sha256(verifiedEncounterCalls(bytes, caller, custom->entries)) !=
                            caller["compiledSha256"].toString().toLatin1())
                            throw Error("Changed shared encounter caller");
                        for (const auto &call : caller["calls"].toArray()) {
                            const auto offset = call.toObject()["offset"].toInt();
                            bytes.replace(offset, 4, acceptedRomBytes(at + offset, 4));
                        }
                    }
                }
            }
            if (enabled && at == 0x27a0000) {
                const auto imports = custom ? custom->entries : QMap<QString, quint32>{};
                const quint32 enemy = u32(bytes, 52);
                if (u32(bytes, 40) != imports.value("lc_round_mode") ||
                    u32(bytes, 44) != imports.value("lc_menu_iterator") ||
                    (capacity && enemy != capacity->base) ||
                    (enemy == 0x80195560 ? u32(bytes, 48) != 0x801971f2 :
                     (enemy < 0x80250000 || enemy > 0x803f0000 || (enemy & 65535) ||
                      u32(bytes, 48) != enemy + 0x3802)))
                    throw Error("Invalid High Attack battle imports");
                bytes.replace(40, 16, QByteArray(16, 0));
            }
            const bool overrides = at == 0x21cbc4 && rom.bytes().mid(0x27b0000, 4) == "OBSO";
            const auto field = overrides ? (active ? "combinedSha256" : "overrideSha256")
                                         : (active ? "nativeSha256" : "retailSha256");
            if (sha256(bytes) != site[field].toString().toLatin1())
                throw Error("Unrecognized High Attack owner: " + site["name"].toString());
        }
        result.installation_ = enabled ? Installation::Native : Installation::Retail;
        result.enabled_ = result.original_ = enabled;
        result.legacyV23_ = enabled;
    } catch (const Error &e) {
        result.unavailable_ = QString::fromUtf8(e.what());
    }
    return result;
}
void HighAttack::setEnabled(bool value) {
    if (!available()) throw Error(unavailable_);
    enabled_ = value;
}
} // namespace lordly
