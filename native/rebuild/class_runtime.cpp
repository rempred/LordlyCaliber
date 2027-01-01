#include "engine/scenario_member_runtime.h"
#include "rebuild/class_runtime.h"
#include "engine/action_text.h"
#include "engine/location_text.h"
#include "rebuild/tu_patch_compiler.h"
#include "engine/rom_writer.h"
#include "rebuild/export_contracts.h"
#include "rebuild/scene_logic.h"
#include "rebuild/attack_runtime.h"
#include "rebuild/capacity_runtime.h"
#include "rebuild/leader_affinity.h"
#include "rebuild/pose_runtime.h"
#include "engine/class_text.h"
#include "engine/art_resource_links.h"
#include "engine/promotion.h"
#include "engine/shop_runtime.h"
#include "engine/weapon_types.h"
#include "engine/mission_tables.h"
#include "engine/mission_runtime.h"
#include "engine/expanded_promotion_resource.h"
#include "engine/automatic_promotion_owner.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <algorithm>

namespace lordly {
namespace {
struct ClassRamCeilingOverflow {};

ClassRuntimeBuild
buildClassRuntimeImpl(const ClassData &classes, const Compiler &compiler, const QString &directory,
                      quint32 dataRomOffset, bool expandedSaves,
                      const std::function<QByteArray(quint32, quint32)> &residentBuilder,
                      const ItemData *items, CapacityRuntimeBuild *capacity, const AttackData *attacks,
                      const LeaderAffinity *affinity, bool customStoryFlags,
                      const ConsumableTreeInput *consumableTrees, const QByteArray &missionTables,
                      const NewCampaignInput *campaign, bool wideIdleHeight,
                      const MovementInput *movement, bool sceneLogic, bool userExtension,
                      bool fixPetrifiedLeader, bool zeroSmcHighAttack,
                      const QByteArray &customFlagDefaults, const ConsumableData *consumables,
                      int bagCapacity, quint32 sortNamesKey, quint32 ramBase, quint32 ramCeiling,
                      bool probeOnly, bool throwCeilingOverflow, quint32 captionRomOffset) {
    if (ramCeiling != 0x80400000U && ramCeiling != 0x80800000U)
        throw Error("Unsupported class runtime RAM ceiling");
    const quint32 ramFloor = (!probeOnly && ramCeiling > 0x80400000U) ? 0x80740000U : 0x80243db0U;
    if ((ramBase & 15U) || ramBase < ramFloor || ramBase >= ramCeiling)
        throw Error("Class runtime RAM base is outside its permanent range");
    auto checkCeiling = [&](quint32 end, const char *message) {
        if (end > ramCeiling) {
            if (throwCeilingOverflow)
                throw ClassRamCeilingOverflow{};
            throw Error(message);
        }
    };
    ClassRuntimeBuild result;
    result.data = classes.build(ramBase, ramCeiling);
    // Reserve an 80-byte shift-proof native service table (LC_NSVC_COUNT * 4) for
    // slab:cold-boot-loader-00040e80 symbols called by pre-linker LC05CLAS modules.
    // Initialized with retail defaults here and patched with ShiftableLinker's final
    // linked VRAM addresses immediately after linkPatches().
    {
        while (result.data.bytes.size() % 16) result.data.bytes.append(char(0));
        result.data.layout.nativeServices =
            result.data.layout.indexBase + quint32(result.data.bytes.size());
        QByteArray svcTable(20 * 4, 0);
        static constexpr quint32 kDefaultNativeServices[18] = {
            0x8016fef4U, // 0: event_flag_test
            0x8016fe78U, // 1: event_flag_set
            0x8016b6fcU, // 2: inventory_find_equipment_index
            0x8016f614U, // 3: equipment_get_rank
            0x8016b0f4U, // 4: func_00040FF4
            0x8016f540U, // 5: item_get_target_mode
            0x8016cf64U, // 6: save_encode_player_roster
            0x8016cd90U, // 7: save_reset_probe_bits
            0x8016cdccU, // 8: save_load_probe_bits
            0x8016cdf4U, // 9: save_store_probe_bits
            0x801702f8U, // 10: event_flag_test_word_argument
            0x8017049cU, // 11: event_flag_set_indexed
            0x8016b774U, // 12: inventory_recount_equipped
            0x8017aa18U, // 13: func_00050918
            0x8017aaf4U, // 14: func_000509f4
            0x8018f481U, // 15: D_8018F481 (data pointer)
            0x80186210U, // 16: func_0005c110
            0x8016eba4U, // 17: character_apply_level_up
        };
        for (int i = 0; i < 18; ++i)
            put32(svcTable, i * 4, kDefaultNativeServices[i]);
        result.data.bytes += svcTable;
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
    }
    if (items) {
        result.data.layout.items = result.data.layout.end;
        result.data.layout.itemCount = int(items->entries().size());
        result.data.bytes += items->build(result.data.layout.items);
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
    }
    if (attacks) {
        AttackPlacement placed;
        placed.address = result.data.layout.end;
        placed.captionRomOffset = captionRomOffset;
        placed.romOffset = dataRomOffset + quint32(result.data.bytes.size());
        placed.records = placed.address + AttackData::recordOffset;
        placed.settings = placed.address + AttackData::settingsOffset;
        placed.count = int(attacks->entries().size());
        const auto bytes = compileAttackRuntime(*attacks, placed, compiler, directory,
            [&](quint32 address) {
                return capacity ? capacity->relocated(address, result.data.layout) : address;
            }, zeroSmcHighAttack);
        placed.size = quint32(bytes.size());
        result.data.bytes += bytes;
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
        result.attacks = placed;
        if (capacity) capacity->attackRecords = placed.records;
    }
    result.preCapacityBytes = quint32(result.data.bytes.size());
    if(capacity) {
        if(capacity->base<result.data.layout.end || capacity->storage.isEmpty())
            throw Error("Capacity storage overlaps class or item data");
        result.data.bytes+=QByteArray(capacity->base-result.data.layout.end,0)+capacity->storage;
        result.data.layout.end=result.data.layout.indexBase+quint32(result.data.bytes.size());
    }
    if (customStoryFlags) {
        const QByteArray defaults =
            customFlagDefaults.size() == 64 ? customFlagDefaults : QByteArray(64, 0);
        result.data.layout.customFlags = result.data.layout.end;
        result.data.bytes += defaults; // live custom story flags bank (initialized for cold boot)
        result.data.bytes += defaults; // immutable defaults bank at customFlags + 64
        result.data.layout.end += 128;
    }
    const bool needsBagRuntime = consumables != nullptr || bagCapacity > ConsumableData::retailBagCapacity;
    if (consumables) {
        while (result.data.bytes.size() % 16) result.data.bytes.append(char(0));
        result.data.layout.consumables = result.data.layout.indexBase + quint32(result.data.bytes.size());
        result.data.layout.consumableCount = int(consumables->entries().size());
        result.data.layout.sortNamesKey = sortNamesKey;
        result.data.bytes += consumables->build(result.data.layout.consumables);
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
    }
    if (needsBagRuntime) {
        const int cap = std::clamp(bagCapacity, ConsumableData::retailBagCapacity, ConsumableData::maximumBagCapacity);
        while (result.data.bytes.size() % 16) result.data.bytes.append(char(0));
        result.data.layout.itemInventory = result.data.layout.indexBase + quint32(result.data.bytes.size());
        result.data.layout.itemInventoryCapacity = cap;
        const int invBytes = ((cap * 4) + 15) & ~15;
        result.data.bytes += QByteArray(invBytes, 0);
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
    }
    const bool needsEquipInvRuntime = items != nullptr && items->entries().size() > 278;
    if (needsEquipInvRuntime) {
        const int eqCap = std::clamp(int(items->entries().size()), 279, 510);
        while (result.data.bytes.size() % 16) result.data.bytes.append(char(0));
        result.data.layout.equipmentInventory = result.data.layout.indexBase + quint32(result.data.bytes.size());
        result.data.layout.equipmentInventoryCapacity = eqCap;
        const int eqBytes = ((eqCap * 4) + 15) & ~15;
        result.data.bytes += QByteArray(eqBytes, 0);
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
    }
    auto relocateRuntime = [&](quint32 at) -> quint32 {
        if (at >= 0x80187bccU && at < 0x8018aa70U)
            return result.data.layout.indexBase + (at - 0x80187bccU);
        if (result.data.layout.consumables && at >= 0x8018e6ccU && at < 0x8018e6ccU + 45U * 12U)
            return result.data.layout.consumables + (at - 0x8018e6ccU);
        if (result.data.layout.itemInventory && at >= 0x80193ac0U && at < 0x80193ac0U + 40U * 4U)
            return result.data.layout.itemInventory + (at - 0x80193ac0U);
        if (result.data.layout.equipmentInventory && at >= 0x80196b00U && at < 0x80196f58U)
            return result.data.layout.equipmentInventory + (at - 0x80196b00U);
        return capacity ? capacity->relocated(at, result.data.layout) : at;
    };
    if (capacity || expandedSaves || customStoryFlags || needsBagRuntime || needsEquipInvRuntime ||
        result.data.layout.count > 165) {
        const quint32 codecAddress = (result.data.layout.end + 15U) & ~15U;
        result.data.bytes += QByteArray(codecAddress - result.data.layout.end, 0);
        const quint32 squadRam = capacity ? capacity->relocated(0x801971f0U, result.data.layout) : 0x801971f0U;
        result.saves = buildSaveRuntime(result.data.layout.discovery, compiler, directory, codecAddress,
                                        capacity != nullptr, result.data.layout.customFlags,
                                        result.data.layout.itemInventory,
                                        result.data.layout.itemInventory ? result.data.layout.itemInventoryCapacity : 40,
                                        squadRam, result.data.layout.nativeServices,
                                        result.data.layout.equipmentInventory,
                                        result.data.layout.equipmentInventory ? result.data.layout.equipmentInventoryCapacity : 278);
        result.data.bytes += result.saves->compression.bytes;
        while (result.data.bytes.size() % 16) result.data.bytes.append(char(0));
        if(capacity) {
            if(result.saves->capacityMigration.address!=result.data.layout.indexBase+result.data.bytes.size())
                throw Error("Save migration disagrees with its permanent allocation");
            result.data.bytes+=result.saves->capacityMigration.bytes;
            while(result.data.bytes.size()%16)result.data.bytes.append(char(0));
        }
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
        checkCeiling(result.data.layout.end, "Save compression exceeds permanent class storage");
        result.placement.saves = result.saves->placement;
    }
    if (!missionTables.isEmpty()) {
        while (result.data.bytes.size() % 16) result.data.bytes.append(char(0));
        result.missionTableAddress = result.data.layout.indexBase + quint32(result.data.bytes.size());
        result.data.bytes += missionTables;
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
        checkCeiling(result.data.layout.end, "Extended mission tables exceed permanent class storage");
    }
    auto reclaimStart =
        result.saves ? result.saves->placement.endAddress() : ClassRuntimeBuild::reclaimedStart;
    if (residentBuilder && !probeOnly) {
        if (reclaimStart > ClassRuntimeBuild::reclaimedEnd)
            throw Error("Expanded saves leave no resident extension allocation");
        result.resident =
            residentBuilder(reclaimStart, ClassRuntimeBuild::reclaimedEnd - reclaimStart);
        if (result.resident.isEmpty() || result.resident.size() % 16 ||
            quint64(reclaimStart) + result.resident.size() > ClassRuntimeBuild::reclaimedEnd)
            throw Error("Resident extension exceeds its reclaimed class allocation");
        result.placement.residentAddress = reclaimStart;
        result.placement.residentBytes = quint32(result.resident.size());
        result.placement.residentChecksum = crc32(result.resident);
        reclaimStart += result.placement.residentBytes;
    }
    if (movement) {
        while (result.data.bytes.size() % 16) result.data.bytes.append(char(0));
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
        auto input = *movement;
        input.classCount = result.data.layout.count;
        result.movement = buildMovementDataRuntime(
            input, result.data.layout.end, dataRomOffset + quint32(result.data.bytes.size()),
            compiler, directory, [&](quint32 a) {
                if (capacity) return capacity->relocated(a, result.data.layout);
                const auto rel = relocateRuntime(a);
                if (rel != a) return rel;
                if (a >= 0x80187bcc && a < 0x8018aa70) return result.data.layout.indexBase + a - 0x80187bcc;
                return a;
            }, result.data.layout.nativeServices);
        result.data.bytes += result.movement->data;
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
    }
    if(capacity) {
        compileCapacityRuntime(*capacity,result.data.layout.end,result.data.layout,compiler,directory);
        result.data.bytes+=capacity->code;
        result.data.layout.end=result.data.layout.indexBase+quint32(result.data.bytes.size());
    }
    if (affinity) {
        while (result.data.bytes.size()%16) result.data.bytes.append(char(0));
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
        const auto affinityData = affinity->runtimeData();
        result.affinityRomOffset = dataRomOffset + quint32(result.data.bytes.size());
        result.affinityAddress = result.data.layout.end;
        result.affinitySize = quint32(affinityData.size());
        result.affinitySha256 = QByteArray::fromHex(sha256(affinityData));
        result.data.bytes += affinityData;
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
        checkCeiling(result.data.layout.end, "Combat affinity exceeds permanent class storage");
        (void)fixPetrifiedLeader;
    }
    if(consumableTrees){
        while(result.data.bytes.size()%16)result.data.bytes.append(char(0));
        result.data.layout.end=result.data.layout.indexBase+quint32(result.data.bytes.size());
        result.consumableTrees=buildConsumableTrees(*consumableTrees,result.data.layout.end,
            dataRomOffset+quint32(result.data.bytes.size()),compiler,directory,
            relocateRuntime,
            result.data.layout.customFlags,
            result.data.layout.consumables ? result.data.layout.consumableCount : ConsumableData::retailCount,
            result.data.layout.itemInventory ? result.data.layout.itemInventoryCapacity : ConsumableData::retailBagCapacity,
            result.data.layout.nativeServices,
            result.data.layout.equipmentInventory ? result.data.layout.equipmentInventoryCapacity : 278);
        result.data.bytes+=result.consumableTrees->data;
        result.data.layout.end=result.data.layout.indexBase+quint32(result.data.bytes.size());
    }
    (void)campaign;
    (void)wideIdleHeight;
    (void)sceneLogic;
    quint32 userExtLoaderEntry = 0;
    if (userExtension) {
        while (result.data.bytes.size() % 16)
            result.data.bytes.append(char(0));
        const quint32 loaderAddr = result.data.layout.indexBase + quint32(result.data.bytes.size());
        const QByteArray loaderSource =
            "typedef unsigned int u32;\n"
            "void lc_raw_dma_read(u32, void *, u32);\n"
            "void lc_ext_clear(void *, u32);\n"
            "void lc_ext_inval_icache(void *, u32);\n"
            "void lc_load_user_ext(void) {\n"
            "    void *ram_dst = (void *)0x80500000U;\n"
            "    volatile u32 *hdr_uc = (volatile u32 *)0xA0500000U;\n"
            "    lc_raw_dma_read(0x27C5B00U, ram_dst, 32);\n"
            "    if (hdr_uc[0] == 0x4C433036U && hdr_uc[1] == 0x55455854U) {\n"
            "        u32 rom_at = hdr_uc[3];\n"
            "        u32 load_bytes = hdr_uc[5];\n"
            "        u32 bss_bytes = hdr_uc[6];\n"
            "        lc_raw_dma_read(rom_at, ram_dst, load_bytes);\n"
            "        if (bss_bytes)\n"
            "            lc_ext_clear((void *)((u32)ram_dst + load_bytes), bss_bytes);\n"
            "        lc_ext_inval_icache(ram_dst, load_bytes);\n"
            "    }\n"
            "}\n";
        const auto loaderMod = compiler.compileModule(
            loaderSource, directory, "user_ext_loader", loaderAddr, {},
            {{"lc_raw_dma_read", 0x8009da50U},
             {"lc_ext_clear", 0x80093380U},
             {"lc_ext_inval_icache", 0x800900c0U}});
        userExtLoaderEntry = loaderMod.entries.value("lc_load_user_ext");
        if (!userExtLoaderEntry)
            throw Error("Failed to link User Expansion Pak boot loader");
        result.data.bytes += loaderMod.bytes;
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
        checkCeiling(result.data.layout.end, "User Expansion Pak boot loader exceeds permanent class storage");
    }
    if (customStoryFlags) {
        while (result.data.bytes.size() % 16) result.data.bytes.append(char(0));
        QByteArray metadata(32, 0);
        metadata.replace(0, 8, "LCFLAGS1");
        result.placement.customFlagsGetter = result.saves->code.entries.value("lc_event_story_flag_get");
        result.placement.customFlagsSetter = result.saves->code.entries.value("lc_event_story_flag_set");
        put32(metadata, 8, result.data.layout.customFlags);
        put32(metadata, 12, result.placement.customFlagsGetter);
        put32(metadata, 16, result.placement.customFlagsSetter);
        put32(metadata, 20, 256);
        put32(metadata, 24, 512);
        put32(metadata, 28, crc32(metadata.first(28)));
        result.data.bytes += metadata;
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
        checkCeiling(result.data.layout.end, "Custom story flags exceed permanent class storage");
    }
    if (needsBagRuntime) {
        while (result.data.bytes.size() % 16) result.data.bytes.append(char(0));
        QByteArray bagMeta(32, 0);
        bagMeta.replace(0, 8, "LCBAG001");
        put32(bagMeta, 8, result.data.layout.consumables);
        put32(bagMeta, 12, quint32(result.data.layout.consumableCount));
        put32(bagMeta, 16, result.data.layout.itemInventory);
        put32(bagMeta, 20, quint32(result.data.layout.itemInventoryCapacity));
        put32(bagMeta, 24, result.data.layout.sortNamesKey);
        put32(bagMeta, 28, crc32(bagMeta.first(28)));
        result.data.bytes += bagMeta;
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
        checkCeiling(result.data.layout.end, "Expanded consumables and bag exceed permanent class storage");
    }
    if (needsEquipInvRuntime) {
        while (result.data.bytes.size() % 16) result.data.bytes.append(char(0));
        QByteArray eqMeta(32, 0);
        eqMeta.replace(0, 8, "LCEQINV1");
        put32(eqMeta, 8, result.data.layout.equipmentInventory);
        put32(eqMeta, 12, quint32(result.data.layout.equipmentInventoryCapacity));
        put32(eqMeta, 28, crc32(eqMeta.first(28)));
        result.data.bytes += eqMeta;
        result.data.layout.end = result.data.layout.indexBase + quint32(result.data.bytes.size());
        checkCeiling(result.data.layout.end, "Expanded equipment inventory exceeds permanent class storage");
    }
    if (probeOnly)
        return result;
    result.dataRomOffset = dataRomOffset;
    if ((dataRomOffset & 15) || dataRomOffset < 0x2800000 ||
        quint64(dataRomOffset) + result.data.bytes.size() > 0x4000000)
        throw Error("Class data needs an aligned allocation within the cartridge address range");
    auto readAcceptedHeader = [](const QString &name) {
        QFile f(":/game/accepted/library/include/" + name);
        if (!f.open(QIODevice::ReadOnly))
            throw Error("Missing accepted C header: " + name);
        return f.readAll();
    };
    // PersonalNames::character_assign_name compiles natively in Wave A shiftable C;
    // leave the 32-byte owner hash at l.names + 32 zeroed as the Wave A marker.
    result.data.bytes.replace(result.data.layout.names - result.data.layout.indexBase + 32, 32,
                              QByteArray(32, 0));
    result.compiledData = compiler.compileData(result.data.bytes, directory, "class_data");
    QFile source(":/game/classes/class-runtime.c");
    if (!source.open(QIODevice::ReadOnly))
        throw Error("Missing maintained class initialization source");
    auto header = QString("#define LC_RESERVED_BYTES %1\n"
                          "#define LC_RECLAIM_START %2U\n"
                          "#define LC_RECLAIM_SIZE %3\n"
                          "#define LC_ROM_DATA %4U\n")
                      .arg(result.data.bytes.size())
                      .arg(reclaimStart)
                      .arg(ClassRuntimeBuild::reclaimedEnd - reclaimStart)
                      .arg(dataRomOffset)
                      .toLatin1();
    QMap<QString, quint32> runtimeSymbols{
        {"lc_original_heap_init", (result.attacks && result.attacks->audioInstallEntry) ? result.attacks->audioInstallEntry : 0x80070c60U},
        {"lc_class_data_start", result.data.layout.indexBase},
        {"lc_reclaimed_classes", reclaimStart},
        {"lc_old_appearances", 0x8018ece0},
        {"lc_old_names", 0x8018fec0},
        {"lc_original_pool_add", 0x80070d20},
        {"lc_original_secondary_reset", 0x80070f14},
        {"lc_dma_read", result.saves ? result.saves->code.entries.value("lc_save_load_data") : 0x8009da50}};
    if (result.saves) {
        header += "#define LC_DMA_INVALIDATES_ICACHE 1\n";
    } else {
        runtimeSymbols.insert("lc_inval_icache", 0x800900c0U);
    }
    if (userExtension) {
        header += "#define LC_USER_EXT 1\n";
        runtimeSymbols.insert("lc_load_user_ext", userExtLoaderEntry);
    }
    result.code = compiler.compileModule(source.readAll(), directory, "class_runtime", 0x80187c14,
                                         {{"class_runtime_config.h", header},
                                          {"common/types.h", readAcceptedHeader("common/types.h")}}, runtimeSymbols);
    if (result.code.bytes.size() > ClassPlacement::codeCapacity ||
        result.code.entries.size() != 3 || !result.code.entries.contains("lc_heap_reset") ||
        !result.code.entries.contains("lc_secondary_reset") ||
        !result.code.entries.contains("lc_boot_classes"))
        throw Error("Class initialization module exceeds or disagrees with its runtime layout");
    // Class description routing (0x564d0 + 0x15e498) is compiled natively in Wave A shiftable C.
    result.placement.waveA = true;
    result.placement.descriptionEntry = 0;
    result.placement.layout = result.data.layout;
    result.placement.dataRomOffset = dataRomOffset;
    result.placement.codeBytes = quint32(result.code.bytes.size());
    result.placement.bootEntry = result.code.entries["lc_boot_classes"];
    result.placement.heapEntry = result.code.entries["lc_heap_reset"];
    result.placement.secondaryEntry = result.code.entries["lc_secondary_reset"];
    result.placement.directory = ClassRuntimeBuild::directoryAddress;
    result.placement.directoryCapacity = ClassRuntimeBuild::directoryCapacity;
    result.descriptor =
        compiler.compileData(result.placement.descriptor(result.compiledData, result.code.bytes),
                             directory, "class_placement");
    return result;
}
} // namespace

ClassRuntimeSizeProbe
probeClassRuntimeSizes(const ClassData &classes, const Compiler &compiler, const QString &directory,
                       quint32 dataRomOffset, bool expandedSaves, const ItemData *items,
                       CapacityRuntimeBuild *capacity, const AttackData *attacks,
                       const LeaderAffinity *affinity, bool customStoryFlags,
                       const ConsumableTreeInput *consumableTrees, const QByteArray &missionTables,
                       const NewCampaignInput *campaign, bool wideIdleHeight,
                       const MovementInput *movement, bool sceneLogic, bool userExtension,
                       bool fixPetrifiedLeader, bool zeroSmcHighAttack,
                       const QByteArray &customFlagDefaults, const ConsumableData *consumables,
                       int bagCapacity, quint32 sortNamesKey, quint32 probeRamBase, quint32 captionRomOffset) {
    std::optional<CapacityRuntimeBuild> capCopy;
    if (capacity) capCopy = *capacity;
    const auto probed = buildClassRuntimeImpl(
        classes, compiler, directory, dataRomOffset, expandedSaves, {}, items,
        capCopy ? &*capCopy : nullptr, attacks, affinity, customStoryFlags, consumableTrees,
        missionTables, campaign, wideIdleHeight, movement, sceneLogic, userExtension,
        fixPetrifiedLeader, zeroSmcHighAttack, customFlagDefaults, consumables, bagCapacity,
        sortNamesKey, probeRamBase, 0x80800000U, true, false, captionRomOffset);
    ClassRuntimeSizeProbe out;
    out.totalBytes = quint32(probed.data.bytes.size());
    out.preCapacityBytes = probed.preCapacityBytes;
    if (capCopy)
        out.postCapacityBytes = probed.data.layout.end - capCopy->base;
    return out;
}

ClassRuntimeBuild
buildClassRuntime(const ClassData &classes, const Compiler &compiler, const QString &directory,
                  quint32 dataRomOffset, bool expandedSaves,
                  const std::function<QByteArray(quint32, quint32)> &residentBuilder,
                  const ItemData *items, CapacityRuntimeBuild *capacity, const AttackData *attacks,
                  const LeaderAffinity *affinity, bool customStoryFlags,
                  const ConsumableTreeInput *consumableTrees, const QByteArray &missionTables,
                  const NewCampaignInput *campaign, bool wideIdleHeight,
                  const MovementInput *movement, bool sceneLogic, bool userExtension,
                  bool fixPetrifiedLeader, bool zeroSmcHighAttack,
                  const QByteArray &customFlagDefaults, const ConsumableData *consumables,
                  int bagCapacity, quint32 sortNamesKey, quint32 ramBase, quint32 ramCeiling,
                  quint32 captionRomOffset) {
    if ((dataRomOffset & 15U) || dataRomOffset < 0x2800000U)
        throw Error("Class data needs an aligned allocation within the cartridge address range");
    if (ramCeiling != 0x80400000U && ramCeiling != 0x80800000U)
        throw Error("Unsupported class runtime RAM ceiling");
    const quint32 ramFloor = (ramCeiling > 0x80400000U) ? 0x80740000U : 0x80243db0U;
    if (ramBase == 0) {
        if (capacity) {
            ramBase = ramFloor;
        } else {
            const auto probe = probeClassRuntimeSizes(
                classes, compiler, directory, dataRomOffset, expandedSaves, items, nullptr,
                attacks, affinity, customStoryFlags, consumableTrees, missionTables, campaign,
                wideIdleHeight, movement, sceneLogic, userExtension, fixPetrifiedLeader,
                zeroSmcHighAttack, customFlagDefaults, consumables, bagCapacity, sortNamesKey,
                0x80243db0U, captionRomOffset);
            if (probe.totalBytes > ramCeiling - ramFloor)
                throw Error("Permanent class runtime exceeds available permanent RDRAM");
            const quint32 paddedBytes =
                (probe.totalBytes + 64U <= ramCeiling - ramFloor) ? (probe.totalBytes + 64U) : probe.totalBytes;
            quint32 targetBase = (ramCeiling - paddedBytes) & ~0xFFFU;
            if (targetBase < ramFloor)
                throw Error("Permanent class runtime exceeds available permanent RDRAM");
            for (int attempt = 0; attempt < 2; ++attempt) {
                try {
                    return buildClassRuntimeImpl(
                        classes, compiler, directory, dataRomOffset, expandedSaves, residentBuilder,
                        items, nullptr, attacks, affinity, customStoryFlags, consumableTrees,
                        missionTables, campaign, wideIdleHeight, movement, sceneLogic, userExtension,
                        fixPetrifiedLeader, zeroSmcHighAttack, customFlagDefaults, consumables,
                        bagCapacity, sortNamesKey, targetBase, ramCeiling, false, attempt == 0, captionRomOffset);
                } catch (const ClassRamCeilingOverflow &) {
                    if (targetBase < ramFloor + 0x1000U)
                        throw Error("Permanent class runtime exceeds available permanent RDRAM");
                    targetBase -= 0x1000U;
                }
            }
            throw Error("Permanent class runtime exceeds available permanent RDRAM");
        }
    }
    return buildClassRuntimeImpl(
        classes, compiler, directory, dataRomOffset, expandedSaves, residentBuilder, items,
        capacity, attacks, affinity, customStoryFlags, consumableTrees, missionTables, campaign,
        wideIdleHeight, movement, sceneLogic, userExtension, fixPetrifiedLeader, zeroSmcHighAttack,
        customFlagDefaults, consumables, bagCapacity, sortNamesKey, ramBase, ramCeiling, false, false, captionRomOffset);
}
QByteArray linkClassRuntime(const Rom &rom, const ClassRuntimeBuild &build,
                            const QByteArray &expandedPromotionSlot) {
    rom.requireSupported();
    if (rom.revision() != 0 || build.code.address != ClassPlacement::codeRamAddress ||
        build.compiledData != build.data.bytes ||
        build.resident.size() != build.placement.residentBytes ||
        (!build.resident.isEmpty() && crc32(build.resident) != build.placement.residentChecksum) ||
        build.descriptor != build.placement.descriptor(build.compiledData, build.code.bytes))
        throw Error("Class runtime build does not match its declared layout");
    const auto prior = ClassPlacement::read(rom);
    if (prior && prior->layout.customFlags && !build.data.layout.customFlags)
        throw Error("Rebuilding classes must preserve their custom story flags");
    if (prior && prior->saves.installed() && !build.saves)
        throw Error("Rebuilding this class allocation also requires its expanded save runtime");
    if (prior && prior->residentBytes && build.resident.isEmpty() && !build.removeResident)
        throw Error("Rebuilding classes also requires preserving their resident extension");
    if (prior && (prior->waveAPromotion || !prior->runtimeInventory.isEmpty()) &&
        expandedPromotionSlot.isEmpty() && prior->layout.count != build.data.layout.count)
        throw Error("Growing expanded classes also requires rebuilding their menu data");
    const auto catalog = classRelocationCatalog();
    const auto original = catalog["originalBases"].toObject();
    const QMap<QString, quint32> nextBases = {
        {"classes", build.data.layout.indexBase},
        {"appearances", build.data.layout.appearances},
        {"dialogueAppearances", build.data.layout.dialogueAppearances()},
        {"fieldSprites", build.data.layout.fieldSprites()},
        {"directory", build.placement.directory},
        {"items", build.data.layout.items ? build.data.layout.items : 0x8018c400U}};
    const QMap<QString, quint32> previousBases = {
        {"classes", prior ? prior->layout.indexBase : quint32(original["classes"].toDouble())},
        {"appearances",
         prior ? prior->layout.appearances : quint32(original["appearances"].toDouble())},
        {"dialogueAppearances", prior ? prior->layout.dialogueAppearances()
                                     : quint32(original["dialogueAppearances"].toDouble())},
        {"fieldSprites", prior ? prior->layout.fieldSprites() : ClassDataLayout::retailFieldSprites},
        {"directory", prior ? prior->directory : quint32(original["directory"].toDouble())},
        {"items", prior && prior->layout.items ? prior->layout.items : 0x8018c400U}};
    const QMap<QString, quint32> nextCalls = {
        {"lc_boot_classes", build.placement.bootEntry},
        {"lc_heap_reset", build.placement.heapEntry},
        {"lc_secondary_reset", build.placement.secondaryEntry}};
    QMap<QString, quint32> previousCalls;
    if (prior)
        previousCalls = {{"lc_boot_classes", prior->bootEntry},
                         {"lc_heap_reset", prior->heapEntry},
                         {"lc_secondary_reset", prior->secondaryEntry}};
    QMap<qsizetype, quint32> patches;
    auto patch = [&](qsizetype site, quint32 value) {
        if (patches.contains(site) && patches[site] != value)
            throw Error("Class relocation conflicts at z64 " + QString::number(site, 16));
        patches[site] = value;
    };
    // Wave A links all shiftable owners (>= 0x39810) natively in ShiftableLinker.
    // Only the 14 non-shiftable early-boot owners (0x1000..0x5fc0) are patched here.
    for (const auto entry : catalog["owners"].toArray()) {
        const auto owner = entry.toObject();
        const qsizetype start = owner["start"].toInt(), size = owner["size"].toInt();
        if (start >= 0x39810)
            continue;
        auto canonical = MissionTables::canonicalCode(rom, start, size);
        if (canonical.size() != size)
            throw Error("Truncated class runtime owner");
        for (const auto value : owner["references"].toArray()) {
            const auto ref = value.toObject();
            const auto group = ref["group"].toString();
            const auto highSite = ref["high"].toInt(), lowSite = ref["low"].toInt();
            const auto high = u32(rom.bytes(), start + highSite),
                       low = u32(rom.bytes(), start + lowSite);
            const bool signedLow = low >> 26 != 13;
            const quint32 addend = ref["addend"].toInt();
            auto highPart = [&](quint32 address) {
                return (address + (signedLow ? 0x8000U : 0U)) >> 16;
            };
            auto highWord = [&](quint32 address) {
                return (high & 0xffff0000U) | highPart(address);
            };
            auto lowWord = [&](quint32 address) { return (low & 0xffff0000U) | (address & 65535); };
            const auto before = previousBases.value(group) + addend;
            const auto retail = quint32(original[group].toDouble()) + addend;
            const bool fixed = ref["fixedAddress"].toBool();
            const auto after = fixed ? retail : nextBases.value(group) + addend;
            const bool previousMatches = high == highWord(before) && low == lowWord(before);
            const bool fixedMatches = fixed && high == highWord(retail) && low == lowWord(retail);
            if (!nextBases.contains(group) || high >> 26 != 15 || (!previousMatches && !fixedMatches))
                throw Error("Class reference disagrees with its declared prior placement");
            put32(canonical, highSite, highWord(retail));
            put32(canonical, lowSite, lowWord(retail));
            patch(start + highSite, highWord(after));
            patch(start + lowSite, lowWord(after));
        }
        for (const auto value : owner["calls"].toArray()) {
            const auto call = value.toObject();
            const auto at = call["offset"].toInt();
            const auto symbol = call["symbol"].toString();
            const auto word = u32(rom.bytes(), start + at);
            const auto originalTarget = quint32(call["originalTarget"].toDouble());
            const auto previousTarget = prior ? previousCalls.value(symbol) : originalTarget;
            if (!nextCalls.contains(symbol) || (word >> 26 != 2 && word >> 26 != 3) ||
                ((word & 0x3ffffffU) << 2) != (previousTarget & 0xfffffffU))
                throw Error("Class initialization call was changed outside its rebuild");
            put32(canonical, at, (word & 0xfc000000U) | ((originalTarget >> 2) & 0x3ffffffU));
            patch(start + at, (word & 0xfc000000U) | ((nextCalls[symbol] >> 2) & 0x3ffffffU));
        }
        for (const auto value : owner["constants"].toArray()) {
            const auto field = value.toObject();
            const auto at = field["offset"].toInt();
            const auto word = u32(rom.bytes(), start + at);
            const bool capacity = field["field"] == "directoryCapacity";
            const bool high = field["field"] == "codeCacheEndHigh";
            const auto half = [high](quint32 address) {
                return high ? (address + 0x8000U) >> 16 : address & 65535U;
            };
            const auto retail = capacity ? 4U : half(0x80186310U);
            const auto previous = prior ? (capacity ? quint32(prior->directoryCapacity)
                                                    : half(prior->instructionEnd()))
                                        : retail;
            const auto next = capacity ? quint32(build.placement.directoryCapacity)
                                       : half(build.placement.instructionEnd());
            if ((word & 65535) != previous)
                throw Error("Class allocator/cache preparation disagrees with its prior layout");
            put32(canonical, at, (word & 0xffff0000U) | retail);
            patch(start + at, (word & 0xffff0000U) | next);
        }
        if (QString::fromLatin1(sha256(canonical)) != owner["retailSha256"].toString())
            throw Error("Unrecognized early-boot class owner at z64 " + QString::number(start, 16));
    }
    const auto at = build.placement.dataRomOffset;
    const auto bytes = build.compiledData.size();
    const auto end = quint64(at) + bytes;
    if (at < quint64(rom.bytes().size()) &&
        (!prior || at != prior->dataRomOffset ||
         (bytes > prior->layout.end - prior->layout.indexBase &&
          quint64(prior->dataRomOffset) + prior->layout.end - prior->layout.indexBase !=
              quint64(rom.bytes().size()))))
        throw Error("Expanded class allocation would overwrite unrelated ROM data");
    if (!build.affinityOwner.isEmpty() && !LeaderAffinity::load(rom).unavailable().isEmpty())
        throw Error("Cannot replace unrecognized combat-affinity code");
    RomWriter writer(rom.bytes());
    writer.derived({{0x10,0x18}});
    const auto &image=writer.bytes();
    if (prior && prior->residentBytes)
        writer.write("class-storage",prior->residentAddress - ClassPlacement::residentDelta,
                      QByteArray(prior->residentBytes, 0));
    if (prior)
        writer.write("class-storage",prior->dataRomOffset,
                      QByteArray(prior->layout.end - prior->layout.indexBase, char(-1)));
    if (prior && at == prior->dataRomOffset && end < quint64(image.size()) &&
        quint64(prior->dataRomOffset) + prior->layout.end - prior->layout.indexBase ==
            quint64(image.size()))
        writer.resize("class-storage",qsizetype(end));
    if (end > quint64(image.size()))
        writer.resize("class-storage",qsizetype(end));
    writer.edit("class-references",[&](QByteArray &candidate) {
        for (auto it = patches.begin(); it != patches.end(); ++it)
            put32(candidate, it.key(), it.value());
    });
    auto paddedCode = build.code.bytes;
    paddedCode.append(QByteArray(ClassPlacement::codeCapacity - paddedCode.size(), 0));
    writer.write("class-storage",ClassPlacement::codeRomOffset,paddedCode);
    auto placement = build.placement;
    if (prior && prior->residentBytes && build.saves) {
        const qsizetype priorStart = prior->residentAddress - ClassPlacement::residentDelta;
        writer.allow("save-runtime", "class-storage",
                     {{priorStart, priorStart + qsizetype(prior->residentBytes)}});
    }
    if (build.saves) writer.edit("save-runtime",[&](QByteArray &candidate) {
        placement.saves=installSaveRuntime(candidate,*build.saves,prior ? prior->saves : SavePlacement{});
    }, exportOwners("save-runtime"));
    if (!build.resident.isEmpty())
        writer.write("class-storage",placement.residentAddress - ClassPlacement::residentDelta,build.resident);
    const auto descriptor = placement.descriptor(build.compiledData, build.code.bytes);
    writer.write("class-storage",ClassPlacement::descriptorRomOffset,descriptor);
    writer.write("class-storage",at,build.compiledData);
    if (!build.affinityOwner.isEmpty())
        writer.write("leader-affinity",LeaderAffinity::offset,build.affinityOwner);
    if(build.consumableTrees)writer.apply("consumable-trees",installConsumableTrees(image,*build.consumableTrees),exportOwners("consumable-trees"));
    if (build.attacks) {
        const auto old = rom.bytes().mid(AttackPlacement::descriptorOffset, AttackPlacement::descriptorSize);
        if (!AttackPlacement::read(rom) && old != QByteArray(AttackPlacement::descriptorSize, char(-1)))
            throw Error("The attack descriptor area contains unrelated data");
        const auto &p = *build.attacks;
        const auto h = p.descriptor(build.compiledData.mid(p.address - build.data.layout.indexBase, p.size));
        writer.write("attack-metadata",AttackPlacement::descriptorOffset,h);
    }
    if (!expandedPromotionSlot.isEmpty()) {
        const auto resource = ExpandedPromotionResource::decode(expandedPromotionSlot);
        if (!resource.isWaveA || resource.data.classCount != build.data.layout.count)
            throw Error("Wave A expanded promotion container disagrees with class count");
        const auto slot = rom.bytes().mid(ExpandedPromotionResource::romOffset,
                                          ExpandedPromotionResource::slotSize);
        const auto priorPromotion = Promotion::load(rom);
        if (!priorPromotion.expanded &&
            std::any_of(slot.begin(), slot.end(), [](char byte) { return quint8(byte) != 255; }))
            throw Error("Expanded promotion allocation is occupied");
        if (priorPromotion.directGates)
            writer.write("promotion-menus",0x27b0800,QByteArray(1024,char(-1)));
        writer.write("promotion-menus",ExpandedPromotionResource::romOffset,expandedPromotionSlot);
    }
    writer.edit("checksum",Rom::updateChecksum);
    ClassData::load(Rom::fromBytes(image));
    if (!expandedPromotionSlot.isEmpty())
        Promotion::load(Rom::fromBytes(image));
    return image;
}
} // namespace lordly
