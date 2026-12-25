#include "rebuild/save_runtime.h"
#include "rebuild/tu_patch_compiler.h"
#include <QByteArray>
#include <QString>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
namespace lordly {
SaveRuntimeBuild buildSaveRuntime(quint32 discovery, const Compiler &compiler,
                                  const QString &directory, quint32 compressionAddress,
                                  bool expandedArmies, quint32 customFlagsRam,
                                  quint32 itemInventoryRam, int bagCapacity,
                                  quint32 squadRecordsRam) {
    auto source = [](const QString &name) {
        QFile file(":/game/classes/" + name);
        if (!file.open(QIODevice::ReadOnly))
            throw Error("Missing maintained save source " + name);
        return file.readAll();
    };
    SaveRuntimeBuild result;
    QMap<QString,QByteArray> headers{{"save_format.h",source("save_format.h")},
        {"save_compression.h",source("save_compression.h")},{"save_checksums.h",source("save_checksums.h")}};
    headers.insert(gameHeaders({"common/types.h", "game/army_records.h", "game/character_record.h"}));
    // Image migration must coexist with the optional resident encounter
    // extension. Like the codec, format/image helpers live in permanent class
    // storage, loaded and instruction-cache-invalidated before gameplay.
    const auto codecSource = source("save-compression.c") + "\n" + source("save-format.c") +
        "\n" + source("save-image.c");
    result.compression = compiler.compileModule(codecSource, directory,
                                                "save_compression", compressionAddress, headers, {});
    QMap<QString, quint32> services = {{"lc_save_cache", 0x800a83b8},
                                          {"lc_save_dirty", 0x800a83bc},
                                          {"lc_discovery_flags", discovery},
                                          {"g_unlocked_class_flags", 0x80196a76},
                                          {"lc_native_save_alloc", 0x80070f30},
                                          {"lc_native_save_free", 0x800712c4},
                                          {"lc_native_sram_io", 0x8008a0f0},
                                          {"save_encode_player_roster", 0x8016cf64},
                                          {"lc_native_save_cleanup", 0x80074bf0},
                                          {"lc_save_callbacks", 0x800a824c},
                                          {"save_reset_probe_bits", 0x8016cd90},
                                          {"save_load_probe_bits", 0x8016cdcc},
                                          {"save_store_probe_bits", 0x8016cdf4},
                                          {"lc_native_clear", 0x80093380}};
    for (const auto &name : {QString("lc_save_frame_encode"), QString("lc_save_frame_decode"),
                             QString("lc_save_data_crc")}) {
        if (!result.compression.entries.contains(name)) throw Error("Missing save compression service");
        services.insert(name, result.compression.entries.value(name));
    }
    services.insert("lc_native_invalidate_code", 0x800900c0);
    services.insert("lc_native_class_dma", 0x8009da50);
    const QByteArray prepareCode = "\nvoid lc_native_invalidate_code(void *, unsigned int);\n"
        "void lc_native_class_dma(unsigned int, void *, unsigned int);\n"
        "void lc_save_load_data(unsigned int rom, void *data, unsigned int size) {\n"
        "    lc_native_class_dma(rom, data, size);\n"
        "    lc_native_invalidate_code(data, size);\n}\n";
    QByteArray capacityCode;
    services.insert(result.compression.entries);
    {
        QFile header(":/game/scenarios/capacity-save.h");
        if (!header.open(QIODevice::ReadOnly))
            throw Error("Missing expanded-army save header");
        headers["capacity-save.h"] = header.readAll();
    }
    if(expandedArmies) {
        QFile migration(":/game/scenarios/capacity-save.c");
        if(!migration.open(QIODevice::ReadOnly))
            throw Error("Missing expanded-army save migration");
        QByteArray capDefs;
        if (itemInventoryRam)
            capDefs += "#define LC_CONSUMABLE_BAG 1\n";
        if (customFlagsRam)
            capDefs += "#define LC_CUSTOM_STORY_FLAGS 1\n";
        capacityCode = capDefs + "\n" + migration.readAll();
        services["lc_save_expand_capacity"]=(compressionAddress+quint32(result.compression.bytes.size())+15U)&~15U;
    }
    if (customFlagsRam) {
        services["lc_custom_story_flags"] = customFlagsRam;
        services["lc_custom_story_flags_defaults"] = customFlagsRam + 64U;
        services["lc_native_story_flag_get"] = 0x801702f8U;
        services["lc_native_story_flag_set"] = 0x8017049cU;
    }
    if (itemInventoryRam) {
        services["lc_item_inventory"] = itemInventoryRam;
        services["lc_squad_records"] = squadRecordsRam;
        services["lc_inventory_recount_equipped"] = 0x8016b774U;
    }
    QByteArray defines;
    if (customFlagsRam)
        defines += "#define LC_CUSTOM_STORY_FLAGS 1\n";
    if (itemInventoryRam) {
        defines += "#define LC_CONSUMABLE_BAG 1\n";
        defines += QString("#define LC_BAG_CAPACITY %1U\n").arg(bagCapacity).toLatin1();
        defines += QString("#define LC_SAVE_RUNTIME_FORMAT %1\n").arg(expandedArmies ? 8 : 7).toLatin1();
    } else if (customFlagsRam) {
        defines += QString("#define LC_SAVE_RUNTIME_FORMAT %1\n").arg(expandedArmies ? 5 : 4).toLatin1();
    } else if (expandedArmies) {
        defines += "#define LC_SAVE_RUNTIME_FORMAT 3\n";
    }
    const auto runtimeSource=defines+source("save-runtime.c")+prepareCode+
        (customFlagsRam ? source("event-flags.c") : QByteArray{});
    result.code=compiler.compileModule(runtimeSource,directory,"save_runtime",SavePlacement::ramAddress,headers,services);
    if(expandedArmies) {
        auto migrationServices = result.code.entries;
        migrationServices.insert(result.compression.entries);
        result.capacityMigration=compiler.compileModule(capacityCode,directory,"capacity_migration",
            services["lc_save_expand_capacity"],headers,migrationServices);
        services["lc_save_expand_capacity"]=result.capacityMigration.entries.value("lc_save_expand_capacity");
        const auto rebound=compiler.compileModule(runtimeSource,directory,"save_runtime",SavePlacement::ramAddress,headers,services);
        if(!services["lc_save_expand_capacity"] || rebound.entries!=result.code.entries || rebound.bytes.size()!=result.code.bytes.size())
            throw Error("Linking the save migration changed resident service placement");
        result.code=rebound;
    }
    result.placement.codeBytes = quint32(result.code.bytes.size());
    result.placement.codeChecksum = crc32(result.code.bytes);
    result.placement.version = itemInventoryRam ? 6 : (customFlagsRam ? 5 : 4);
    result.placement.validate();
    for (const auto value : saveRuntimeCatalog()["pakOwners"].toArray()) {
        const auto row = value.toObject();
        const auto symbol = row["symbol"].toString();
        const int start = row["start"].toInt();
        const int size = row["size"].toInt();
        const auto delta = quint32(row["delta"].toDouble());
        if (!result.code.entries.contains(symbol))
            throw Error("Missing compiled Controller Pak runtime service: " + symbol);
        const auto acceptedOwner = compiler.acceptedOwner(start);
        QMap<QString, QByteArray> pakHeaders;
        for (const auto &hv : acceptedOwner["headers"].toArray()) {
            const auto h = hv.toObject();
            QFile hf(":/game/" + h["source"].toString());
            if (!hf.open(QIODevice::ReadOnly))
                throw Error("Missing accepted Controller Pak header: " + h["name"].toString());
            const auto hBytes = hf.readAll();
            if (sha256(hBytes) != h["sha256"].toString().toLatin1())
                throw Error("Accepted Controller Pak header changed: " + h["name"].toString());
            pakHeaders.insert(h["name"].toString(), hBytes);
        }
        QMap<QString, quint32> pakSymbols;
        const auto baseSyms = acceptedOwner["symbols"].toObject();
        for (auto it = baseSyms.begin(); it != baseSyms.end(); ++it)
            pakSymbols.insert(it.key(), quint32(it.value().toDouble()));
        pakSymbols.insert(symbol, result.code.entries.value(symbol));
        const quint32 ownerAddress = delta + quint32(start);
        auto pakSource = source(row["source"].toString());
        if (acceptedOwner["symbol"] == "save_menu_import_pak_note_to_slot" &&
            acceptedOwner["ownerSymbol"] == "func_00074a9c")
            pakSource.prepend("#define func_00074a9c save_menu_import_pak_note_to_slot\n");
        const auto compiled = compiler.compileModule(
            pakSource, directory, symbol, ownerAddress, pakHeaders,
            pakSymbols);
        const auto entryName = acceptedOwner["symbol"].toString();
        if (compiled.entries.value(entryName) != ownerAddress || compiled.bytes.isEmpty() ||
            compiled.bytes.size() > size)
            throw Error("Controller Pak C owner exceeds or shifts its original allocation");
        result.pakFragments[start] =
            compiled.bytes + QByteArray(size - compiled.bytes.size(), 0);
    }
    return result;
}
SavePlacement installSaveRuntime(QByteArray &rom, const SaveRuntimeBuild &build,
                                 const SavePlacement &prior) {
    prior.verify(rom);
    auto next = build.placement;
    next.validate();
    if (!next.installed() || build.code.address != SavePlacement::ramAddress ||
        next.codeBytes != build.code.bytes.size() || next.codeChecksum != crc32(build.code.bytes))
        throw Error("Save module disagrees with its allocation");
    const auto catalog = saveRuntimeCatalog();
    if (!prior.installed()) {
        auto ranges = catalog["owners"].toArray();
        ranges.append(catalog["callbacks"]);
        for (const auto value : ranges) {
            const auto row = value.toObject();
            if (sha256(rom.mid(row["start"].toInt(), row["size"].toInt())) !=
                row["retailSha256"].toString().toLatin1())
                throw Error("Unrecognized save runtime owner at z64 " +
                            QString::number(row["start"].toInt(), 16));
        }
    }
    if (prior.version < 2)
        for (const auto value : catalog["pakOwners"].toArray()) {
            const auto row = value.toObject();
            if (sha256(rom.mid(row["start"].toInt(), row["size"].toInt())) !=
                row["retailSha256"].toString().toLatin1())
                throw Error("Unrecognized Controller Pak runtime owner");
        }
    if (prior.version < 3)
        for (const auto value : catalog["lifecycleOwners"].toArray()) {
            const auto row = value.toObject();
            if (sha256(rom.mid(row["start"].toInt(), row["size"].toInt())) !=
                row["retailSha256"].toString().toLatin1())
                throw Error("Unrecognized new-game reset owner");
        }
    if (prior.version < 4)
        for (const auto value : catalog["suspendMenuOwners"].toArray()) {
            const auto row = value.toObject();
            if (sha256(rom.mid(row["start"].toInt(), row["size"].toInt())) !=
                row["retailSha256"].toString().toLatin1())
                throw Error("Unrecognized suspend menu owner");
        }
    auto entry = [&](const QString &name) {
        if (!build.code.entries.contains(name))
            throw Error("Missing save entry " + name);
        return build.code.entries[name];
    };
    // The class linker has moved all class records before reclaiming their old
    // storage. Keep executable storage excluded from every later heap reset.
    rom.replace(SavePlacement::romAddress, next.codeBytes, build.code.bytes);
    for (const auto value : catalog["owners"].toArray()) {
        const auto row = value.toObject();
        const auto at = row["start"].toInt();
        put32(rom, at, 0x08000000U | ((entry(row["symbol"].toString()) >> 2) & 0x3ffffffU));
        put32(rom, at + 4, 0);
    }
    const auto table = catalog["callbacks"].toObject()["start"].toInt();
    put32(rom, table + 28 + 8, entry("lc_save_main_payload"));
    put32(rom, table + 4 * 28, entry("lc_discovery_init"));
    put32(rom, table + 4 * 28 + 4, entry("lc_discovery_load"));
    put32(rom, table + 4 * 28 + 8, entry("lc_discovery_save"));
    put32(rom, table + 4 * 28 + 12, 0x1844);
    if (next.version == 5 || (next.version >= 6 && build.code.entries.contains("lc_custom_flags_init"))) {
        put32(rom, table + 5 * 28, entry("lc_custom_flags_init"));
        put32(rom, table + 5 * 28 + 4, entry("lc_custom_flags_load"));
        put32(rom, table + 5 * 28 + 8, entry("lc_custom_flags_save"));
        put32(rom, table + 5 * 28 + 12, 0x1864);
    } else if (next.version >= 6) {
        rom.replace(table + 5 * 28, 28, QByteArray(28, 0));
    }
    if (next.version >= 6) {
        put32(rom, table + 6 * 28, entry("lc_consumable_bag_init"));
        put32(rom, table + 6 * 28 + 4, entry("lc_consumable_bag_load"));
        put32(rom, table + 6 * 28 + 8, entry("lc_consumable_bag_save"));
        put32(rom, table + 6 * 28 + 12, 0x18a4);
    }
    for (const auto value : catalog["pakOwners"].toArray()) {
        const auto row = value.toObject();
        const auto start = row["start"].toInt(), size = row["size"].toInt();
        if (!build.pakFragments.contains(start) || build.pakFragments[start].size() != size)
            throw Error("Missing Controller Pak rebuild fragment");
        rom.replace(start, size, build.pakFragments[start]);
    }
    for (const auto value : catalog["lifecycleOwners"].toArray()) {
        const auto row = value.toObject();
        put32(rom, row["call"].toInt(),
              0x0c000000U | ((entry(row["symbol"].toString()) >> 2) & 0x3ffffffU));
    }
    for (const auto value : catalog["suspendMenuOwners"].toArray()) {
        const auto row = value.toObject();
        put32(rom, row["call"].toInt(), 0x0c000000U | ((entry(row["symbol"].toString()) >> 2) & 0x3ffffffU));
        put32(rom, row["resultDelay"].toInt(), 0);
    }
    next.ownerChecksum = saveRuntimeOwnerChecksum(rom, next.version);
    next.verify(rom);
    return next;
}
} // namespace lordly
