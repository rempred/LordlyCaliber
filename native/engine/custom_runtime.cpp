#include "engine/art_resource_links.h"
#include "engine/attack_data.h"
#include "engine/custom_runtime.h"
#include "engine/class_data.h"
#include "engine/creature_rewards.h"
#include "engine/encounter_rate.h"
#include "engine/promotion.h"
#include "rebuild/accepted_rom.h"
#include "engine/high_attack.h"
#include "engine/shiftable_manifest.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
namespace lordly {
QJsonObject customCallerCatalog() {
    QFile file(":/game/encounters/custom-owners/catalog.json");
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing custom encounter caller catalog");
    return QJsonDocument::fromJson(file.readAll()).object();
}
QStringList customRuntimeEntries() {
    return {"lc_custom_select", "lc_custom_materialize", "lc_read_rewards", "lc_roll_reward",
            "lc_card_message", "lc_card_text", "lc_custom_persuade", "lc_custom_retreat",
            "lc_talk_target", "lc_talk_result", "lc_free_player_slot", "lc_class_values",
            "lc_action_budget", "lc_round_mode", "lc_menu_iterator"};
}
static void validate(const CustomPlacement &p, const QStringList &names) {
    if ((!p.profileCount && p.slotCount == 10) || p.slotCount < 10 || p.slotCount > 32 || p.profileCount > 256U * p.slotCount ||
        p.dataSize !=
            p.indexSize() + p.profileCount * CustomPlacement::profileBytes + p.pairsSize() ||
        p.dataOffset < 0x2800000 || p.dataOffset % 16 ||
        quint64(p.dataOffset) + p.dataSize > 0x4000000 || p.codeBytes % 16 ||
        (!p.waveA && !p.codeBytes) || (p.waveA && p.codeBytes != 0) ||
        p.residentBytes != p.codeBytes + CustomPlacement::stateBytes ||
        p.codeAddress < ClassPlacement::residentBegin || p.codeAddress % 16 ||
        quint64(p.codeAddress) + p.residentBytes > ClassPlacement::residentEnd ||
        p.stateAddress != p.codeAddress + p.codeBytes)
        throw Error("Unsupported custom encounter data or resident allocation");
    if (p.waveA)
        return;
    QSet<quint32> addresses;
    if (p.entries.size() != names.size())
        throw Error("Incomplete custom encounter entry directory");
    for (const auto &name : names) {
        const auto at = p.entries.value(name);
        if (!at || at % 4 || at < p.codeAddress || at >= p.stateAddress || addresses.contains(at))
            throw Error("Custom encounter entry is outside its code or overlaps another entry");
        addresses.insert(at);
    }
}
QByteArray CustomPlacement::descriptor(const QByteArray &data, const QByteArray &resident) const {
    const auto names = customRuntimeEntries();
    validate(*this, names);
    if (data.size() != dataSize || resident.size() != residentBytes ||
        resident.sliced(codeBytes) != QByteArray(stateBytes, 0))
        throw Error("Custom encounter payload disagrees with its allocation");
    QByteArray h(descriptorSize, 0);
    h.replace(0, 8, "LC05NEUT");
    put32(h, 8, waveA ? 5 : 4);
    put32(h, 44, slotCount);
    put32(h, 12, dataOffset);
    put32(h, 16, dataSize);
    put32(h, 20, profileCount);
    put32(h, 24, stateAddress);
    put32(h, 28, codeAddress);
    put32(h, 32, codeBytes);
    put32(h, 36, residentBytes);
    put32(h, 40, crc32(data));
    put32(h, 48, crc32(resident));
    if (!waveA)
        for (int i = 0; i < names.size(); ++i)
            put32(h, 64 + i * 4, entries[names[i]]);
    put32(h, 124, crc32(h.first(124)));
    return h;
}
std::optional<CustomPlacement> CustomPlacement::read(const Rom &rom) {
    const auto h = rom.bytes().mid(descriptorOffset, descriptorSize);
    if (!h.startsWith("LC05NEUT"))
        return std::nullopt;
    rom.requireSupported();
    const auto version = h.size() == descriptorSize ? u32(h, 8) : 0;
    if (rom.revision() != 0 || (version != 4 && version != 5) || u32(h, 44) < 10 || u32(h, 44) > 32 ||
        h.mid(52, 12) != QByteArray(12, 0) ||
        u32(h, 124) != crc32(h.first(124)))
        throw Error("Damaged custom encounter descriptor");
    CustomPlacement p;
    p.waveA = (version == 5);
    p.slotCount = int(u32(h, 44));
    p.dataOffset = u32(h, 12);
    p.dataSize = u32(h, 16);
    p.profileCount = u32(h, 20);
    p.stateAddress = u32(h, 24);
    p.codeAddress = u32(h, 28);
    p.codeBytes = u32(h, 32);
    p.residentBytes = u32(h, 36);
    const auto names = customRuntimeEntries();
    if (!p.waveA) {
        for (int i = 0; i < names.size(); ++i)
            p.entries[names[i]] = u32(h, 64 + i * 4);
    }
    validate(p, names);
    const auto classes = ClassPlacement::read(rom);
    if (!classes || classes->residentAddress != p.codeAddress ||
        classes->residentBytes != p.residentBytes || classes->residentChecksum != u32(h, 48))
        throw Error("Custom encounter code is not reserved by the class allocator");
    const auto data = rom.bytes().mid(p.dataOffset, p.dataSize);
    if (data.size() != p.dataSize || crc32(data) != u32(h, 40) ||
        rom.bytes().mid(p.stateAddress - ClassPlacement::residentDelta, stateBytes) !=
            QByteArray(stateBytes, 0))
        throw Error("Custom encounter data differs from its declared allocation");
    int profiles = 0;
    for (int key = 0; key < 256; ++key)
        for (int slot = 0; slot < p.slotCount; ++slot) {
            const auto pointer = u32(data, (key * p.slotCount + slot) * 4);
            if (!pointer)
                continue;
            const auto expected = p.dataOffset + p.indexSize() + profiles * profileBytes;
            if (pointer != expected || ++profiles > int(p.profileCount) ||
                u8(data, pointer - p.dataOffset + 5) != key ||
                u8(data, pointer - p.dataOffset + 6) != slot)
                throw Error("Custom encounter index points outside its profile or to another key");
        }
    if (profiles != int(p.profileCount))
        throw Error("Custom encounter profile count disagrees with its index");
    return p;
}
QByteArray verifiedEncounterCalls(QByteArray code, const QJsonObject &spec,
                                  const QMap<QString, quint32> &entries) {
    // Mask only verified C imports in the digest. Never modify the installed code.
    for (const auto &item : spec["calls"].toArray()) {
        const auto call = item.toObject();
        const auto at = call["offset"].toInt();
        const auto word = u32(code, at);
        const auto target = 0x80000000U | ((word & 0x03ffffffU) << 2);
        if ((word >> 26) != 3 || target != entries.value(call["entry"].toString()))
            throw Error("Changed C import in " + spec["name"].toString());
        put32(code, at, 0);
    }
    return code;
}
QByteArray CustomPlacement::canonicalReferences(const QByteArray &owner, qsizetype start) const {
    if (waveA)
        return owner;
    auto result = owner;
    if (start == EncounterRate::romOffset) {
        const int at = EncounterRate::policyOffset + 20;
        if (u32(owner, at) != entries.value("lc_custom_select"))
            throw Error("Changed custom encounter selector");
        put32(result, at, 0);
    }
    // Attack playback authenticates this shared caller independently.
    if (start == 0x21ebbc) {
        for (const auto &v : customCallerCatalog()["owners"].toArray()) {
            const auto spec = v.toObject();
            if (spec["start"].toInt() != start) continue;
            verifiedEncounterCalls(owner, spec, entries);
            for (const auto &item : spec["calls"].toArray()) {
                const auto at = item.toObject()["offset"].toInt();
                result.replace(at, 4, acceptedRomBytes(start + at, 4));
            }
        }
    }
    return result;
}
void verifyCustomCallers(const Rom &rom, const std::optional<CustomPlacement> &placement) {
    if (placement && placement->waveA)
        return;
    const auto classes = ClassPlacement::read(rom);
    const auto attacks = AttackPlacement::read(rom);
    const auto highAttack = HighAttack::load(rom);
    const auto manifest = ShiftableManifest::read(rom);
    const auto isOwnerShifted = [&](int at) -> bool {
        if (!manifest)
            return false;
        if (at == 0xe5968)
            return manifest->shiftedScopes.contains("ovl_02");
        if (at == 0x10ddb4)
            return manifest->shiftedScopes.contains("ovl_07");
        if (at == 0x23b048)
            return manifest->shiftedScopes.contains("slab:cold-boot-loader-0023a3a0");
        if (at >= 0x213b10 && at < 0x22a280)
            return manifest->shiftedScopes.contains("slab:resource-loader-00213b10");
        return false;
    };
    const auto catalog = customCallerCatalog();
    for (const auto &v : catalog["dependencies"].toArray()) {
        const auto d = v.toObject();
        const int depStart = d["start"].toInt();
        const int ovlId = (depStart >= 0x387c0 && ((depStart - 0x387c0) % 40) == 0)
                              ? (depStart - 0x387c0) / 40
                              : -1;
        if (ovlId >= 0 && manifest && manifest->retailOverlayDescriptors.contains(ovlId))
            continue;
        if (sha256(rom.bytes().mid(depStart, d["size"].toInt())) !=
            d["sha256"].toString().toLatin1())
            throw Error("Custom encounter overlay dependency changed");
    }
    for (const auto &v : catalog["owners"].toArray()) {
        const auto owner = v.toObject();
        const auto at = owner["start"].toInt(), size = owner["size"].toInt();
        if (isOwnerShifted(at) && !(at == 0x21ebbc && attacks && !attacks->waveA))
            continue;
        auto code = rom.bytes().mid(at, size);
        if (attacks) code = attacks->canonicalOwner(rom,code,at);
        if (classes) {
            // The class relocation proof includes the next entry's first word.
            // Supply that context without ever overwriting the adjacent member.
            if (at == 0x10ddb4) code += rom.bytes().mid(at + size, 4);
            code = classes->canonicalReferences(code, at).first(size);
        }
        if (placement)
            code = verifiedEncounterCalls(code, owner, placement->entries);
        if (highAttack.available() && highAttack.enabled())
            code = HighAttack::canonicalReferences(code, at);
        validateArtOwnerLinks(rom, at, size);
        if (code.size() != size || sha256(canonicalArtOwner(code, at)) != owner[placement ? "compiledSha256" : "retailSha256"].toString().toLatin1())
            throw Error("Unrecognized " + QString(placement ? "compiled" : "retail") +
                        " custom encounter caller at z64 " + QString::number(at, 16) +
                        " (digest " + sha256(canonicalArtOwner(code, at)) + ")");
    }
}
} // namespace lordly
