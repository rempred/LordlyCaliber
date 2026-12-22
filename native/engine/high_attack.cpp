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
        const bool shiftedBattle =
            manifest && (manifest->shiftedScopes.contains("slab:resource-loader-00213b10") ||
                         manifest->shiftedScopes.contains("ovl_10"));
        if (!enabled && shiftedBattle) {
            const auto tailSite = definition()["sites"].toArray().first().toObject();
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
