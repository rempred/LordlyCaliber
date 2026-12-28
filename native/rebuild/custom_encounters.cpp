#include "rebuild/compiler.h"
#include "rebuild/encounter_owners.h"
#include "engine/art_resource_links.h"
#include "rebuild/custom_encounters.h"
#include "engine/class_data.h"
#include "engine/creature_rewards.h"
#include "engine/high_attack.h"
#include "engine/scenario_rates.h"
#include <QFile>
#include <QJsonArray>
namespace lordly {
QByteArray removeCustomInstallation(const Rom &rom, const CustomPlacement &previous,
                                    const Compiler &compiler, const QString &directory) {
    const auto actual = CustomPlacement::read(rom);
    if (!actual || actual->dataOffset != previous.dataOffset ||
        actual->dataSize != previous.dataSize || actual->entries != previous.entries)
        throw Error("Custom encounter removal disagrees with its installed allocation");
    auto image = previous.waveA ? rom.bytes()
                                : rebuildCustomCallers(rom, compiler, directory, {}, actual);
    image.replace(CustomPlacement::descriptorOffset, CustomPlacement::descriptorSize,
                  QByteArray(CustomPlacement::descriptorSize, char(-1)));
    if (quint64(previous.dataOffset) + previous.dataSize == quint64(image.size()))
        image.truncate(previous.dataOffset);
    else
        image.replace(previous.dataOffset, previous.dataSize,
                      QByteArray(previous.dataSize, char(-1)));
    return image;
}
QByteArray installCustomEncounters(const Rom &rom, const CustomSquads &squads,
                                   const CustomRuntimeBuild &runtime, const Compiler &compiler,
                                   const QString &directory,
                                   const std::optional<CustomPlacement> &previous,
                                   const QByteArray &poolPairs, int poolSlots) {
    const auto at = runtime.indexRomOffset;
    auto expected = squads.bytes(at, poolSlots);
    if (poolSlots > 10) {
        if (poolPairs.size() != 45 * poolSlots * 2) throw Error("Expanded encounter pairs are incomplete");
        expected += poolPairs;
        while (expected.size() % 4) expected.append(char(0));
    }
    if (expected.isEmpty())
        throw Error("Cannot install an empty custom squad library");
    const auto classes = ClassPlacement::read(rom);
    if (!classes || classes->residentAddress != runtime.code.address ||
        classes->residentBytes != runtime.bytes.size() ||
        rom.bytes().mid(runtime.code.address - ClassPlacement::residentDelta,
                        runtime.bytes.size()) != runtime.bytes ||
        runtime.stateAddress != runtime.code.address + runtime.code.bytes.size())
        throw Error("Custom encounter runtime was not reserved and linked by the class rebuild");
    squads.validateFormations(ClassData::load(rom));
    if (rom.bytes().mid(CustomPlacement::descriptorOffset, CustomPlacement::descriptorSize) !=
        QByteArray(CustomPlacement::descriptorSize, char(-1)))
        throw Error("Custom encounter descriptor allocation is occupied");
    if (at < quint64(rom.bytes().size()) &&
        (!previous || at != previous->dataOffset || expected.size() > previous->dataSize ||
         rom.bytes().mid(at, expected.size()) != QByteArray(expected.size(), char(-1))))
        throw Error("Custom squad library would overwrite unrelated cartridge data");
    const auto classEnd =
        quint64(classes->dataRomOffset) + classes->layout.end - classes->layout.indexBase;
    if (at < classEnd && quint64(at) + expected.size() > classes->dataRomOffset)
        throw Error("Custom squad library overlaps rebuilt classes");
    const auto data = compiler.compileData(expected, directory, "custom_squad_library");
    if (data != expected)
        throw Error("Compiled custom squads disagree with their source");
    CustomPlacement placed;
    placed.waveA = true;
    placed.slotCount = poolSlots;
    placed.dataOffset = at;
    placed.dataSize = quint32(data.size());
    placed.profileCount = quint32(squads.profiles().size());
    placed.codeAddress = runtime.stateAddress;
    placed.codeBytes = 0;
    placed.residentBytes = quint32(runtime.bytes.size());
    placed.stateAddress = runtime.stateAddress;
    auto image = rom.bytes();
    if (quint64(at) + data.size() > quint64(image.size()))
        image.append(QByteArray(at + data.size() - image.size(), char(-1)));
    image.replace(at, data.size(), data);
    image.replace(CustomPlacement::descriptorOffset, CustomPlacement::descriptorSize,
                  placed.descriptor(data, runtime.bytes));
    const auto reopened = Rom::fromBytes(image);
    if (CustomSquads::load(reopened, classes->layout.count).json() != squads.json())
        throw Error("Custom squad export failed readback");
    return image;
}
QByteArray rebuildCustomCallers(const Rom &rom, const Compiler &compiler, const QString &directory,
                                const QMap<QString, quint32> &entries,
                                const std::optional<CustomPlacement> &previous) {
    verifyCustomCallers(rom, previous);
    const auto rate = EncounterRate::load(rom);
    const auto scenario = ScenarioRates::placement(rom);
    const auto reward = CreatureRewards::placement(rom);
    if (!reward)
        throw Error("Custom encounters require rebuilt class rewards");
    auto image = rom.bytes();
    const auto classes = ClassPlacement::read(rom);
    for (const auto &v : customCallerCatalog()["owners"].toArray()) {
        const auto owner = v.toObject();
        const auto at = owner["start"].toInt(), size = owner["size"].toInt();
        auto code = compileBattleCaller(compiler, owner, directory, entries);
        if (code.size() != size)
            throw Error("Custom caller source exceeds its original function");
        if (classes) {
            // The class relocation proof includes the next entry's first word.
            // Supply that context without ever overwriting the adjacent member.
            if (at == 0x10ddb4) code += rom.bytes().mid(at + size, 4);
            code = classes->placedReferences(code, at).first(size);
        }
        image.replace(at, size, retainArtReferences(rom, code, at));
    }
    const auto dispatcher = compileDispatcher(compiler, rate, scenario ? scenario->offset : 0,
                                              directory, "custom_dispatcher", entries);
    image.replace(EncounterRate::romOffset, EncounterRate::codeSize, dispatcher);
    const auto rewards = compileRewards(compiler, *reward, directory, entries);
    image.replace(CreatureRewards::ownerOffset, CreatureRewards::ownerSize,
                  retainArtReferences(rom, rewards, CreatureRewards::ownerOffset));
    return image;
}
QMap<QString, quint32> customEncounterServices() {
    return {{"lc_staged_scenario", 0x8018f481},
            {"g_battle_clash_descriptor", 0x801976d8},
            {"g_scenario_character_records", 0x80195560},
            {"g_player_character_records", 0x80193bc0},
            {"g_squad_records", 0x801971f0},
            {"resource_dma_read", 0x8009dbb8},
            {"resource_free", 0x800712c4},
            {"func_000ec838", 0x8019fad8},
            {"battle_roster_find_first_side_one", 0x801c940c},
            {"battle_get_session_flags", 0x801c8afc},
            {"battle_command_next_offset", 0x801d96a0},
            {"g_battle_command_stream", 0x801ce8c0},
            {"lc_dma_read", 0x8009da50},
            {"lc_random", 0x80092a60},
            {"character_build_from_class", 0x801d0840},
            {"lc_actor_at_index", 0x801c8fe8},
            {"lc_persuasion_filter_a", 0x801c8e30},
            {"lc_persuasion_filter_b", 0x801c8e9c},
            {"lc_persuasion_filter_c", 0x801c8e64},
            {"lc_persuasion_filter_d", 0x801c8e80},
            {"lc_persuasion_eligible", 0x801c8b68},
            {"lc_persuasion_random", 0x8009c7cc}};
}
CustomRuntimeBuild buildCustomRuntime(const Compiler &, const QString &,
                                      quint32 address, quint32 capacity, quint32 indexRomOffset, int poolSlots, int profileCount,
                                      const QMap<QString,quint32> &,
                                      bool) {
    if (poolSlots < 10 || poolSlots > 32 || profileCount < 0 || profileCount > 256 * poolSlots ||
        address < ClassPlacement::residentBegin || address % 16 || capacity % 16 ||
        capacity < CustomRuntimeBuild::stateSize ||
        quint64(address) + capacity > ClassPlacement::residentEnd || indexRomOffset % 16 ||
        indexRomOffset < 0x2800000 || quint64(indexRomOffset) + 256 * poolSlots * 4 + profileCount * 128 +
            (poolSlots > 10 ? ((45 * poolSlots * 2 + 3) & ~3) : 0) > 0x4000000)
        throw Error("Custom encounter runtime requires bounded resident and ROM allocations");
    // Wave A v5: all 15 custom-encounter functions compile natively inside their
    // owning shiftable scopes (ovl_07, ovl_02, 0023a3a0, 00213b10); permanent RAM
    // holds only the 144-byte zeroed LcCustomState struct.
    CompiledModule empty;
    empty.address = address;
    return {empty, QByteArray(CustomRuntimeBuild::stateSize, 0), address, indexRomOffset};
}
} // namespace lordly
