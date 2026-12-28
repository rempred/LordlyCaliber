#include "rebuild/attack_runtime.h"
#include "engine/art_resource_links.h"
#include "engine/custom_runtime.h"
#include "engine/high_attack.h"
#include "engine/capacity_placement.h"
#include "rebuild/tu_patch_compiler.h"
#include "rebuild/elf_linker.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

namespace lordly {
namespace {
quint32 jump(quint32 address) {
    return 0x08000000u | ((address >> 2) & 0x3ffffff);
}
QByteArray resource(const QString &path) {
    QFile file(":/game/attacks/" + path);
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing attack runtime resource: " + path);
    return file.readAll();
}
QByteArray effectTargets(QByteArray bytes, bool install) {
    const auto sites =
        QJsonDocument::fromJson(resource("effect-targets.json")).object()["sites"].toArray();
    for (const auto &value : sites) {
        const auto site = value.toObject();
        const auto at = site["rom"].toInt();
        const auto original = QByteArray::fromHex(site["original"].toString().toLatin1());
        const auto patched = QByteArray::fromHex(site["patched"].toString().toLatin1());
        const auto current = bytes.mid(at, original.size());
        if (original.isEmpty() || original.size() != patched.size() ||
            (current != original && current != patched))
            throw Error(
                "An effect target-list reader contains unrecognized code; it was preserved");
        bytes.replace(at, original.size(), install ? patched : original);
    }
    return bytes;
}
QByteArray hooks(const Rom &rom, const AttackPlacement &placement, bool remove) {
    auto bytes = rom.bytes();
    if (!placement.codeSize)
        return bytes;
    const auto catalog =
        QJsonDocument::fromJson(resource("hooks.json")).object()["hooks"].toArray();
    if (placement.hookCount < 15 || placement.hookCount > quint32(catalog.size()))
        throw Error("Unrecognized attack hook directory");
    const auto directory = placement.romOffset + placement.hooks - placement.address;
    for (int i = 0; i < int(placement.hookCount); ++i) {
        const auto s = catalog[i].toObject();
        const auto words = s["words"].toArray();
        const auto at = quint32(s["rom"].toInteger()), first = quint32(words[0].toInteger()),
                   second = quint32(words[1].toInteger());
        const auto row = directory + i * 24, target = u32(bytes, row + 12);
        if (u32(bytes, row) != at || u32(bytes, row + 4) != first ||
            u32(bytes, row + 8) != second || target < placement.code ||
            target >= placement.code + placement.codeSize || (target & 3))
            throw Error("Invalid attack hook entry");
        // Libmus runs before the class/attack allocation is loaded. Its hooks
        // are installed into resident RAM by the class boot initializer.
        const auto deferred=u32(bytes,row+20);
        const bool earlyAudio = s["deferred"].toBool();
        if(deferred>1 || (deferred && (!earlyAudio || !placement.audioInstallEntry)))
            throw Error("Invalid deferred attack hook");
        if(deferred) {
            if(u32(bytes,at)!=first || u32(bytes,at+4)!=second)
                throw Error("Deferred audio hook contains unrecognized ROM code");
            continue;
        }
        if (u32(bytes, at) != (remove ? jump(target) : first) ||
            u32(bytes, at + 4) != (remove ? 0 : second))
            throw Error(
                QString("An attack hook overlaps unrecognized code at ROM %1").arg(at, 0, 16));
        put32(bytes, at, remove ? first : jump(target));
        put32(bytes, at + 4, remove ? second : 0);
    }
    return bytes;
}
QByteArray captionSearch(QByteArray bytes, bool install) {
    // Native name-to-ID scan: all allocated byte-sized action IDs, not only
    // retail 1..158. The full 256-record table has bounded sentinel entries.
    for(quint32 ram : {0x801af22cu,0x801af234u,0x801af240u}) {
        const auto at=ram-0x7ffbcb70u;
        const quint32 original=0x2bc2009f, expanded=0x2bc200ff;
        if(u32(bytes,at)!=(install?original:expanded))
            throw Error("Battle caption lookup has unrecognized instructions; preserved");
        put32(bytes,at,install?expanded:original);
    }
    return bytes;
}
QByteArray references(const Rom &rom, quint32 before, quint32 after) {
    QFile file(":/game/attacks/relocations.json");
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing attack relocation catalog");
    const auto catalog = QJsonDocument::fromJson(file.readAll()).object();
    auto bytes = rom.bytes();
    QMap<quint32, quint32> patches;
    for (const auto &entry : catalog["owners"].toArray()) {
        const auto owner = entry.toObject();
        const auto start = quint32(owner["start"].toInteger());
        for (const auto &value : owner["references"].toArray()) {
            const auto ref = value.toObject();
            const auto hi = start + quint32(ref["high"].toInt()),
                       lo = start + quint32(ref["low"].toInt());
            const auto high = quint32(ref["highWord"].toInteger()),
                       low = quint32(ref["lowWord"].toInteger());
            const auto add = quint32(ref["addend"].toInt());
            const quint32 carry = low >> 26 == 13 ? 0 : 0x8000;
            const auto highBefore = (high & 0xffff0000) | ((before + add + carry) >> 16);
            const auto lowBefore = (low & 0xffff0000) | ((before + add) & 65535);
            if (u32(bytes, hi) != highBefore || u32(bytes, lo) != lowBefore)
                throw Error(
                    "An attack table reader has unrecognized instructions; its code was preserved");
            const QPair<quint32, quint32> words[] = {
                {hi, (high & 0xffff0000) | ((after + add + carry) >> 16)},
                {lo, (low & 0xffff0000) | ((after + add) & 65535)}};
            for (const auto &[at, word] : words) {
                if (patches.contains(at) && patches[at] != word)
                    throw Error("Attack references share incompatible address instructions");
                patches[at] = word;
            }
        }
    }
    for (auto it = patches.begin(); it != patches.end(); ++it)
        put32(bytes, it.key(), it.value());
    return bytes;
}
} // namespace
QMap<QString, quint32> attackSymbols(const QJsonObject &catalog,
    const std::function<quint32(quint32)> &relocate) {
    QMap<QString, quint32> symbols;
    const auto native = catalog["symbols"].toObject();
    for (auto it = native.begin(); it != native.end(); ++it) {
        const auto address = quint32(it->toInteger());
        symbols[it.key()] = relocate ? relocate(address) : address;
    }
    return symbols;
}

QMap<QString, QByteArray> attackHeaders(bool zeroSmcHighAttack) {
    auto headers = gameHeaders({"common/types.h", "common/bcopy.h", "game/army_records.h", "game/battle_scene.h",
        "game/battle_roster_record.h", "game/battle_roster_types.h", "game/battle_predicates.h",
        "game/battle_record_flag.h", "game/battle_clash.h", "game/battle_child_sprite.h",
        "game/battle_callbacks.h", "game/battle_position_lookup.h", "game/battle_art_lookup.h",
        "game/battle_panel_record.h", "game/battle_dispatch_descriptor.h", "game/battle_image_record.h",
        "game/battle_resolution_record.h", "game/combat_selector.h", "game/combat_evaluator.h",
        "game/character_record.h", "game/class_field_lookups.h", "game/equipment_data.h",
        "game/effect_runtime_e03.h", "game/effect_runtime_e03_internal.h"});
    if (zeroSmcHighAttack) {
        headers["game/battle_scene.h"] = HighAttack::zeroSmcBattleSceneHeader();
        headers["high-attack.h"] = QByteArray("#define LC_ZERO_SMC_HIGH_ATTACK\n") + readBuildFile(":/game/tools/high-attack.h");
    } else {
        headers["high-attack.h"] = readBuildFile(":/game/tools/high-attack.h");
    }
    headers["battle-state.h"] = resource("battle-state.h");
    headers["effect-state.h"] = resource("effect-state.h");
    return headers;
}

QByteArray attackSource(const QString &name) {
    QByteArray prefix;
    if (name == "attack-visual") prefix = resource("effect-image-draw.c");
    if (name == "effect-edits") prefix = resource("effect-colors.c");
    if (name == "attack-audio") prefix = resource("sound-parts.c");
    return prefix + "\n" + resource(name + ".c");
}

QByteArray compileAttackRuntime(const AttackData &attacks, AttackPlacement &p,
                                const Compiler &compiler, const QString &directory,
                                const std::function<quint32(quint32)> &relocateNative,
                                bool zeroSmcHighAttack, bool waveA) {
    auto bytes = attacks.build(p.address,p.romOffset);
    p.code = p.address + quint32(bytes.size());
    const auto config = QJsonDocument::fromJson(resource("hooks.json")).object();
    const auto sites = config["hooks"].toArray();
    auto symbols = attackSymbols(config, relocateNative);
    const auto headers = attackHeaders(zeroSmcHighAttack);
    if (waveA) {
        p.waveA = true;
        const bool customVisuals = attacks.hasCustomVisuals();
        const bool visualEdits = attacks.hasVisualEdits();
        const bool customAudio = attacks.hasCustomAudio();
        const bool sharedPhysical = attacks.hasSharedPhysical();
        p.waveAFlags = (customVisuals ? 1U : 0U) | (visualEdits ? 2U : 0U) |
                       (customAudio ? 4U : 0U) | (sharedPhysical ? 8U : 0U);
        p.captionState = p.address + quint32(bytes.size());
        bytes += QByteArray(32, 0);
        p.strikeState = p.address + quint32(bytes.size());
        bytes += QByteArray(4160, 0);
        if (visualEdits || customAudio) {
            p.effectState = p.address + quint32(bytes.size());
            bytes += QByteArray(8208, 0);
        }
        if (customAudio) {
            p.audioState = p.address + quint32(bytes.size());
            bytes += QByteArray(9248, 0);
            // sound-parts.c and attack_audio_install only touch early-boot libmus symbols
            // (< 0x8016af80, before the first shiftable scope) and permanent RAM; never pass
            // shiftable scope symbols from hooks.json to compileModule.
            QMap<QString, quint32> audioSymbols;
            for (auto it = symbols.cbegin(); it != symbols.cend(); ++it)
                if (it.value() < 0x8016af80U || it.value() >= 0x80243db0U)
                    audioSymbols.insert(it.key(), it.value());
            audioSymbols["lc_audio_state"] = p.audioState;
            for (const auto &value : sites) {
                const auto site = value.toObject();
                if (!site["deferred"].toBool())
                    continue;
                const auto words = site["words"].toArray();
                QByteArray trampoline(16, 0);
                put32(trampoline, 0, quint32(words[0].toInteger()));
                put32(trampoline, 4, quint32(words[1].toInteger()));
                put32(trampoline, 8, jump(quint32(site["address"].toInteger()) + 8));
                audioSymbols[site["original"].toString()] = p.address + quint32(bytes.size());
                bytes += trampoline;
            }
            const auto spModule = compiler.compileModule(
                resource("sound-parts.c"), directory, "attack_sound_parts",
                p.address + quint32(bytes.size()), headers, audioSymbols, true);
            bytes += spModule.bytes;
            bytes += QByteArray((16 - bytes.size() % 16) % 16, 0);
            QMap<QString, quint32> entries;
            for (auto it = spModule.entries.begin(); it != spModule.entries.end(); ++it) {
                entries[it.key()] = it.value();
                audioSymbols[it.key()] = it.value();
            }
            p.audioSubmitEntry = entries.value("lc_audio_submit");
            if (!p.audioSubmitEntry)
                throw Error("Missing compiled attack audio submit entry");
            QByteArray startup = R"(
#include "common/types.h"
u32 disable_interrupts(void);
void restore_interrupts(u32);
void writeback(void *, int);
void invalidate(void *, int);
void original_heap_init(u32, u32);
void lc_attack_initialize_heap(u32 start, u32 size) {
    u32 mask = disable_interrupts();
)";
            for (const auto &value : sites) {
                const auto site = value.toObject();
                const auto name = site["entry"].toString();
                if (!site["deferred"].toBool())
                    continue;
                const auto target = entries.value(name);
                if (!target)
                    throw Error("Missing compiled deferred attack audio entry: " + name);
                const auto callback = name + "_site";
                audioSymbols[callback] = quint32(site["address"].toInteger());
                startup += QString(R"(
    {
        extern volatile u32 %1[2];
        %1[0] = %2U;
        %1[1] = 0;
        writeback((void *)%1, 8);
        invalidate((void *)%1, 8);
    }
)").arg(callback).arg(jump(target)).toLatin1();
            }
            startup += "    restore_interrupts(mask);\n    original_heap_init(start, size);\n}\n";
            const auto installer = compiler.compileModule(
                startup, directory, "attack_audio_install",
                p.address + quint32(bytes.size()), headers, audioSymbols, true);
            p.audioInstallEntry = installer.entries.value("lc_attack_initialize_heap");
            if (!p.audioInstallEntry)
                throw Error("Missing attack audio initializer");
            bytes += installer.bytes;
            bytes += QByteArray((16 - bytes.size() % 16) % 16, 0);
        }
        p.hooks = 0;
        p.hookCount = 0;
        p.spellIndexEntry = 0;
        p.amountEntry = 0;
        p.amountOriginal = 0;
        p.codeSize = quint32(p.address + quint32(bytes.size()) - p.code);
        p.size = quint32(bytes.size());
        if (quint64(p.address) + p.size > 0x80400000)
            throw Error("Attack data exceeds permanent memory");
        return bytes;
    }
    symbols["lc_attack_settings"] = p.settings;
    symbols["lc_attack_records"] = p.records;
    symbols["lc_attack_scratch"] = p.address + AttackData::scratchOffset;
    symbols["lc_caption_data"] = p.address;
    symbols["lc_caption_state"] = p.address + quint32(bytes.size());
    bytes += QByteArray(24,0);
    symbols["lc_effect_state"] = p.address + quint32(bytes.size());
    bytes += QByteArray(8208, 0);
    symbols["lc_audio_state"] = p.address + quint32(bytes.size());
    bytes += QByteArray(9248, 0);
    symbols["lc_strike_state"] = p.address + quint32(bytes.size());
    bytes += QByteArray(4160, 0);
    const auto groupEntriesOffset = bytes.size();
    symbols["lc_attack_group_functions"] = p.address + quint32(groupEntriesOffset);
    bytes += QByteArray(16, 0);
    for (const auto &value : sites) {
        const auto site = value.toObject();
        const auto words = site["words"].toArray();
        QByteArray trampoline(16, 0);
        put32(trampoline, 0, quint32(words[0].toInteger()));
        put32(trampoline, 4, quint32(words[1].toInteger()));
        put32(trampoline, 8, jump(quint32(site["address"].toInteger()) + 8));
        if (!site["original"].toString().isEmpty())
            symbols[site["original"].toString()] = p.address + quint32(bytes.size());
        bytes += trampoline;
    }
    p.amountOriginal = symbols.value("lc_original_amount");
    p.hooks = p.address + quint32(bytes.size());
    p.hookCount = quint32(sites.size());
    const auto directoryOffset = bytes.size();
    bytes += QByteArray((sites.size() * 24 + 15) & ~15, 0);
    QMap<QString, quint32> entries;
    for (const auto &name :
         {QString("attack-caption"), QString("attack-strikes"), QString("attack-runtime"), QString("attack-audio"), QString("effect-edits"), QString("attack-visual"),
          QString("attack-strike-driver"), QString("attack-playback"), QString("attack-generic"),
          QString("attack-select"), QString("attack-combined"), QString("attack-pedra"),
          QString("attack-group-melee"), QString("attack-group-ranged"), QString("attack-group-alternate")}) {
        auto unit = name;
        unit.replace('-', '_');
        const auto module = compiler.compileModule(attackSource(name), directory, unit,
            p.address + quint32(bytes.size()), headers, symbols, true);
        bytes += module.bytes;
        bytes += QByteArray((16 - bytes.size() % 16) % 16, 0);
        for (auto it = module.entries.begin(); it != module.entries.end(); ++it) {
            entries[it.key()] = it.value();
            symbols[it.key()] = it.value();
        }
    }
    // Publish the three resident audio callbacks only after this allocation's
    // DMA has completed. Interrupt masking prevents a half-written callback;
    // native cache services also invalidate Project64's compiled blocks.
    QByteArray startup = R"(
#include "common/types.h"
u32 disable_interrupts(void);
void restore_interrupts(u32);
void writeback(void *, int);
void invalidate(void *, int);
void original_heap_init(u32, u32);
void lc_attack_initialize_heap(u32 start, u32 size) {
    u32 mask = disable_interrupts();
)";
    for (const auto &value : sites) {
        const auto site = value.toObject();
        const auto name = site["entry"].toString();
        if (!site["deferred"].toBool())
            continue;
        const auto callback = name + "_site";
        symbols[callback] = quint32(site["address"].toInteger());
        startup += QString(R"(
    {
        extern volatile u32 %1[2];
        %1[0] = %2U;
        %1[1] = 0;
        writeback((void *)%1, 8);
        invalidate((void *)%1, 8);
    }
)").arg(callback).arg(jump(entries.value(name))).toLatin1();
    }
    startup += "    restore_interrupts(mask);\n    original_heap_init(start, size);\n}\n";
    const auto installer = compiler.compileModule(startup, directory, "attack_audio_install",
        p.address + quint32(bytes.size()), headers, symbols, true);
    p.audioInstallEntry=installer.entries.value("lc_attack_initialize_heap");
    if(!p.audioInstallEntry)throw Error("Missing attack audio initializer");
    bytes+=installer.bytes;bytes+=QByteArray((16-bytes.size()%16)%16,0);
    int groupIndex = 0;
    for (const auto &entry : {"lc_group_melee", "lc_group_ranged", "lc_group_alternate"}) {
        const auto address = entries.value(entry);
        if (!address) throw Error("Missing grouped physical attack entry");
        put32(bytes, groupEntriesOffset + groupIndex++ * 4, address);
    }
    for (int i = 0; i < sites.size(); ++i) {
        const auto site = sites[i].toObject();
        const auto words = site["words"].toArray();
        const auto target = entries.value(site["entry"].toString());
        if (!target)
            throw Error("Missing compiled attack entry: " + site["entry"].toString());
        const auto at = directoryOffset + i * 24;
        put32(bytes, at, quint32(site["rom"].toInteger()));
        put32(bytes, at + 4, quint32(words[0].toInteger()));
        put32(bytes, at + 8, quint32(words[1].toInteger()));
        put32(bytes, at + 12, target);
        put32(bytes, at + 16, symbols.value(site["original"].toString()));
        if (site["deferred"].toBool())
            put32(bytes,at+20,1);
    }
    p.amountEntry = entries.value("lc_attack_amount");
    p.spellIndexEntry = entries.value("lc_attack_spell_index");
    if (!p.amountEntry || !p.spellIndexEntry)
        throw Error("Missing compiled attack entry points");
    const auto used = p.address + quint32(bytes.size()) - p.code;
    if (used > AttackPlacement::codeCapacity)
        throw Error("Attack runtime exceeds its code allocation");
    bytes += QByteArray(AttackPlacement::codeCapacity - used, 0);
    p.codeSize = AttackPlacement::codeCapacity;
    p.size = quint32(bytes.size());
    if (quint64(p.address) + p.size > 0x80400000)
        throw Error("Attack code exceeds permanent memory");
    return bytes;
}
QByteArray removeAttackReferences(const Rom &rom) {
    const auto placement = AttackPlacement::read(rom);
    if (!placement || placement->waveA)
        return rom.bytes();
    auto bytes = hooks(rom, *placement, true);
    if (placement->hookCount >= 51 && u32(bytes, 0x801af22cu - 0x7ffbcb70u) == 0x2bc200ffu)
        bytes = captionSearch(bytes, false);
    return references(Rom::fromBytes(effectTargets(bytes, false)),
                      placement->records, AttackData::retailBase);
}
QByteArray installAttackReferences(const Rom &rom, const AttackPlacement &placement) {
    if (placement.waveA)
        return rom.bytes();
    // Whole-function replacements must not silently bypass an unknown patch.
    // Original-byte wrappers retain the original implementation after their entry.
    const auto catalog =
        QJsonDocument::fromJson(resource("hooks.json")).object()["hooks"].toArray();
    const auto custom = CustomPlacement::read(rom);
    // Capacity relocates native operands inside the replaced functions too.
    // Authenticate its exact patch record, then use its before-image only for
    // owner verification. The installed code and relocated C bindings stay live.
    const auto capacity = CapacityPlacement::read(rom);
    const auto ownerRom = capacity ? capacity->canonical(rom) : rom;
    bool sharedPhysical = false;
    for (int id = 1; id < placement.count; ++id) {
        const auto row = placement.romOffset + AttackData::settingsOffset + id * 32;
        if (u8(rom.bytes(), row + 13) == 1 &&
            u8(rom.bytes(), placement.romOffset + AttackData::recordOffset + id * 16 + 4) < 2)
            sharedPhysical = true;
    }
    for (const auto &value : catalog) {
        const auto site = value.toObject();
        if (sharedPhysical && site.contains("sharedOwnerSha256")) {
            const int at = site["rom"].toInt(), size = site["sharedOwnerSize"].toInt();
            validateArtOwnerLinks(ownerRom, at, size);
            if (size < 8 || sha256(canonicalArtOwner(ownerRom.bytes().mid(at, size), at)) != site["sharedOwnerSha256"].toString().toLatin1())
                throw Error(QString("Shared attack playback cannot replace unrecognized physical attack code at ROM %1")
                                .arg(at, 0, 16));
        }
        if (!site["original"].toString().isEmpty())
            continue;
        const int at = site["rom"].toInt(), size = site["size"].toInt();
        for (const auto &partValue : site["ownerParts"].toArray()) {
            const auto part = partValue.toObject();
            if (sha256(ownerRom.bytes().mid(part["rom"].toInt(),part["size"].toInt())) !=
                    part["sha256"].toString().toLatin1())
                throw Error("Cannot replace modified attack playback tables; their data was preserved");
        }
        auto owner = ownerRom.bytes().mid(at,size);
        if (at==0x21ebbc && custom) owner=custom->canonicalReferences(owner,at);
        if (at==0x21ebbc) {
            const auto highAttack = HighAttack::load(rom);
            if (highAttack.available() && highAttack.enabled())
                owner = HighAttack::canonicalReferences(owner, at);
        }
        if (size < 8 || sha256(owner) != site["sha256"].toString().toLatin1())
            throw Error(
                QString("Cannot replace unrecognized attack code at ROM %1; its code was preserved")
                    .arg(at, 0, 16));
    }
    return effectTargets(
        hooks(Rom::fromBytes(references(rom, AttackData::retailBase, placement.records)), placement,
              false),
        true);
}
} // namespace lordly
