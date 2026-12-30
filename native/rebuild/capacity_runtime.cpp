#include "rebuild/capacity_runtime.h"
#include "engine/capacity_placement.h"
#include "rebuild/accepted_rom.h"
#include <QByteArray>
#include <QFile>
#include <QMap>
#include <QString>
#include <QtTypes>

namespace lordly {
namespace {
QByteArray source(const QString &name) {
    QFile f(":/game/" + name);
    if (!f.open(QIODevice::ReadOnly)) throw Error("Missing capacity source: " + name);
    return f.readAll();
}
void word(CapacityRuntimeBuild &b, quint32 site, quint32 before, quint32 after) {
    if (b.expected.contains(site) && b.expected[site] != before)
        throw Error("Conflicting capacity guards at z64 " + QString::number(site, 16));
    if (b.words.contains(site) && b.words[site] != after)
        throw Error("Conflicting capacity patches at z64 " + QString::number(site, 16));
    b.expected[site] = before;
    b.words[site] = after;
}
} // namespace

const QVector<CapacityArraySpec> &capacityArraySpecs() {
    static const QVector<CapacityArraySpec> specs = {
        {"characters", "lc_enemy_characters", 0x80195560U, 0x1450U, 0x0000U, ""},
        {"soldier_hp", "lc_enemy_soldier_hp", 0x8019532cU, 1U, 0x3500U, ""},
        {"soldier_state", "lc_enemy_soldier_state", 0x80195480U, 1U, 0x3700U, ""},
        {"sources", "lc_capacity_sources", 0x801971f0U, 1250U, 0x3800U, ""},
        {"active_sources", "lc_capacity_active_sources", 0x801977d8U, 50U, 0x3e00U, ""},
        {"objects", "lc_capacity_objects", 0x801f1080U, 50U * 192U, 0x3e40U, "ovl_07"},
        {"pointers", "lc_capacity_pointers", 0x801f0cb0U, 50U * 4U, 0x6c00U, "ovl_07"},
        {"availability", "lc_capacity_availability", 0x801f0bd8U, 200U, 0x6d00U, "ovl_07"},
        {"drops", "lc_capacity_drops", 0x801936b8U, 40U, 0x6e80U, ""},
        {"backups", "lc_capacity_backups", 0x801910f0U, 50U * 192U, 0x6f00U, ""},
    };
    return specs;
}

quint32 CapacityRuntimeBuild::relocated(quint32 a, const ClassDataLayout &classes) const {
    for (const auto &row : capacityArraySpecs())
        if (a >= row.oldVram && a < row.oldVram + row.oldSize)
            return base + row.offset + (a - row.oldVram);
    if (a >= 0x80187bccU && a < 0x8018aa70U)
        return classes.indexBase + (a - 0x80187bccU);
    if (attackRecords && a >= 0x8018aa7cU && a < 0x8018ba7cU)
        return attackRecords + (a - 0x8018aa7cU);
    if (classes.items && a >= 0x8018c40cU && a < 0x8018e6ccU)
        return classes.items + (a - 0x8018c400U);
    if (classes.consumables && a >= 0x8018e6ccU && a < 0x8018e6ccU + 45U * 12U)
        return classes.consumables + (a - 0x8018e6ccU);
    if (classes.itemInventory && a >= 0x80193ac0U && a < 0x80193ac0U + 40U * 4U)
        return classes.itemInventory + (a - 0x80193ac0U);
    if (classes.equipmentInventory && a >= 0x80196b00U && a < 0x80196f58U)
        return classes.equipmentInventory + (a - 0x80196b00U);
    return a;
}

CapacityRuntimeBuild prepareCapacityRuntime(quint32 base, const Rom &rom) {
    rom.requireSupported();
    if (rom.revision() != 0)
        throw Error("Expanded armies require US revision zero");
    if (base < 0x80243db0U || (base & 15U) || base + 0xad00U >= 0x80800000U)
        throw Error("Invalid permanent capacity storage allocation");
    if (u32(rom.bytes(), 0x3864c + 28 + 16) != 0x8016d068U ||
        u32(rom.bytes(), 0x3864c + 28 + 20) != 0x8016d100U ||
        u32(rom.bytes(), 0x3864c + 3 * 28 + 24) != 0xeccU)
        throw Error("Unrecognized early-boot quick-save descriptor");
    CapacityRuntimeBuild b;
    b.base = base;
    b.storage = QByteArray(0xad00, 0);
    for (const auto &a : capacityArraySpecs())
        b.symbols[a.symbol] = base + a.offset;
    b.symbols["lc_enemy_types"] = base + 0x3400U;
    b.symbols["lc_capacity_drops_index"] = base + 0x6e80U - 60U;
    b.symbols["lc_capacity_name_work"] = base + 0x9cc0U;
    b.symbols["lc_capacity_quick_descriptor"] = base + 0xacc0U;
    b.symbols["lc_enemy_soldier_max_hp"] = 0x801953f2U;
    b.symbols["lc_capacity_deployment_rows"] = 0x801969b8U;
    // Read the canonical retail suspend-save enemy descriptor (D_80187618) from the
    // accepted ROM image so repeat exports over shifted slabs never fail readback.
    auto descriptor = acceptedRomBytes(0x5d518, 64);
    if (descriptor.size() != 64 || u32(descriptor, 0) != 0x80195560U ||
        u32(descriptor, 4) != 52U || u32(descriptor, 12) != 100U ||
        u32(descriptor, 16) != 0x801974deU || u32(descriptor, 20) != 25U ||
        u32(descriptor, 28) != 20U || u32(descriptor, 48) != 0U)
        throw Error("Unrecognized enemy save descriptor");
    put32(descriptor, 0, base);
    put32(descriptor, 12, 256U);
    put32(descriptor, 16, b.symbols["lc_capacity_sources"] + 30U * 25U);
    put32(descriptor, 28, 31U);
    b.storage.replace(0xacc0, 64, descriptor);
    return b;
}

void compileCapacityRuntime(CapacityRuntimeBuild &b, quint32 codeAddress,
                            const ClassDataLayout &classes, const Compiler &compiler,
                            const QString &directory) {
    if (!classes.nativeServices)
        throw Error("Capacity runtime requires the LC05CLAS native service table");
    if (!b.code.isEmpty() || (codeAddress & 15U) || codeAddress < b.base + quint32(b.storage.size()))
        throw Error("Invalid capacity code allocation");
    b.codeAddress = codeAddress;
    QMap<QString, QByteArray> headers{
        {"enemy-capacity.h", source("scenarios/enemy-capacity.h")},
        {"capacity-save.h", source("scenarios/capacity-save.h")},
        {"native-services.h", source("classes/native-services.h")},
    };
    headers.insert(gameHeaders({"common/types.h", "game/army_records.h", "game/character_record.h",
                                "game/battle_clash.h", "game/battle_roster_types.h"}));
    QMap<QString, quint32> bindings = b.symbols;
    bindings.insert({
        {"g_squad_records", b.symbols["lc_capacity_sources"]},
        {"g_player_character_records", 0x80193bc0U},
        {"g_scenario_character_records", b.base},
        {"g_battle_side0_source", 0x801976dcU},
        {"g_battle_side1_source", 0x801976e8U},
        {"lc_encounter_active", 0x80193671U},
        {"lc_capacity_clear", 0x80093380U},
        {"lc_capacity_pack", 0x80074494U},
        {"lc_capacity_unpack", 0x800742f4U},
        {"lc_native_services", classes.nativeServices},
    });
    const QByteArray core =
        QByteArray("#define LC_CAPACITY_WAVE_A_CORE 1\n") +
        source("scenarios/enemy-capacity.c") + "\n" +
        source("scenarios/capacity-tags.c") + "\n" +
        source("scenarios/capacity-quick-save.c") + "\n" +
        source("scenarios/capacity-neutral.c");
    const auto compiled = compiler.compileModule(core, directory, "capacity_core",
                                                 b.codeAddress, headers, bindings, true);
    b.entries.insert(compiled.entries);
    b.code = compiled.bytes;
    while (b.code.size() % 16)
        b.code.append(char(0));
    if (quint64(b.codeAddress) + b.code.size() > 0x80800000ULL)
        throw Error("Capacity runtime exceeds permanent RDRAM");
    // Only the three early-boot quick-save table words are written here.
    // All overlay owners, loop bounds, and pool references compile natively in Wave A.
    word(b, 0x3864c + 28 + 16, 0x8016d068U, b.entries.value("lc_capacity_quick_load"));
    word(b, 0x3864c + 28 + 20, 0x8016d100U, b.entries.value("lc_capacity_quick_save"));
    word(b, 0x3864c + 3 * 28 + 24, 0xeccU, 9964U);
}

void applyCapacityRuntime(QByteArray &rom, const CapacityRuntimeBuild &b) {
    for (auto it = b.expected.cbegin(); it != b.expected.cend(); ++it)
        if (u32(rom, it.key()) != it.value())
            throw Error("Unrecognized capacity operand at z64 " + QString::number(it.key(), 16));
    for (auto it = b.words.cbegin(); it != b.words.cend(); ++it)
        put32(rom, it.key(), it.value());
}

QByteArray installCapacityRuntime(const Rom &rom, const CapacityRuntimeBuild &b,
                                  const std::optional<CapacityPlacement> &prior) {
    auto classes = ClassPlacement::read(rom);
    if (!classes || !classes->saves.installed() || b.base < classes->layout.indexBase ||
        quint64(b.codeAddress) + b.code.size() > classes->layout.end)
        throw Error("Capacity code is outside the installed permanent allocation");
    const auto data = rom.bytes().mid(classes->dataRomOffset, classes->layout.end - classes->layout.indexBase);
    if (data.mid(b.base - classes->layout.indexBase, b.storage.size()) != b.storage ||
        data.mid(b.codeAddress - classes->layout.indexBase, b.code.size()) != b.code)
        throw Error("Installed capacity data differs from its linked source");
    auto before = rom.bytes();
    Rom::updateChecksum(before);
    auto image = before;
    applyCapacityRuntime(image, b);
    classes->saves.ownerChecksum = saveRuntimeOwnerChecksum(image, classes->saves.version);
    image.replace(ClassPlacement::descriptorRomOffset, ClassPlacement::descriptorSize,
                  classes->descriptor(data, image.mid(ClassPlacement::codeRomOffset, classes->codeBytes)));
    Rom::updateChecksum(image);
    image = CapacityPlacement::record(before, image, b.base, b.codeAddress, prior, true);
    ClassPlacement::read(Rom::fromBytes(image));
    return image;
}
} // namespace lordly
