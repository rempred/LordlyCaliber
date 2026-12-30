#include "rebuild/agent_extension.h"
#include "engine/class_data.h"
#include "engine/user_extension.h"
#include "rebuild/compiler.h"
#include "rebuild/user_patches.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <cmath>

namespace lordly {
namespace {
QJsonArray strings(std::initializer_list<const char *> values) {
    QJsonArray result;
    for (auto value : values)
        result.append(QString::fromUtf8(value));
    return result;
}
QJsonObject unsupported(const QString &code, const QString &reason, QJsonArray missing) {
    return {{"status", "unsupported"},
            {"code", code},
            {"reason", reason},
            {"missingEvidence", missing}};
}
} // namespace

QJsonObject agentExtensionOptions(const Project &project, const QString &tools,
                                  const QJsonObject &request) {
    for (const auto &key : {"module", "query", "residency"})
        if (request.contains(key) && !request[key].isString())
            throw Error(QString("extension.options requires a string ") + key);
    if (request.contains("newStorage") && !request["newStorage"].isBool())
        throw Error("extension.options newStorage must be a boolean");
    if (request.contains("details") && !request["details"].isBool())
        throw Error("extension.options details must be a boolean");
    auto pageNumber = [&](const char *key, int fallback, int minimum, int maximum) {
        if (!request.contains(key))
            return fallback;
        const auto value = request[key].toDouble(-1);
        if (!request[key].isDouble() || !std::isfinite(value) || value != std::floor(value) ||
            value < minimum || value > maximum)
            throw Error(QString("extension.options invalid ") + key);
        return int(value);
    };
    const int start = pageNumber("start", 0, 0, 1000000), limit = pageNumber("limit", 20, 1, 100);
    if (request.contains("requiredBytes")) {
        const auto value = request["requiredBytes"].toDouble(-1);
        if (!request["requiredBytes"].isDouble() || !std::isfinite(value) || value < 0 ||
            value > 0x4000000 || value != std::floor(value))
            throw Error("extension.options requiredBytes must be an integer from 0 to 67108864");
    }
    const auto wanted = request["module"].toString();
    const auto query = request["query"].toString();
    const auto residency = request["residency"].toString("any");
    QTemporaryDir directory;
    if (!directory.isValid())
        throw Error("Cannot create extension discovery build directory");
    QJsonArray modules, steps;
    const auto build = rebuild(project, tools, directory.path(), {}, &modules, &steps);
    const auto rom = Rom::fromBytes(build.image);
    const auto classes = ClassPlacement::read(rom);
    const auto userExt = UserExtensionPlacement::read(rom);

    Compiler extCompiler(tools);
    extCompiler.authenticate();
    const auto userExtBuild =
        hasEnabledExpansionPakPatches(project.codePatches())
            ? buildUserExpansionPak(project.codePatches(), extCompiler,
                                    QDir(directory.path()).filePath("uext-inspect"))
            : UserExtensionBuild{};

    QJsonArray choices;
    bool namedModuleActive = false;
    QMap<QString, QJsonObject> finalModules;
    for (const auto &value : modules) {
        const auto row = value.toObject();
        const auto name = row["name"].toString();
        if (QRegularExpression("^[A-Za-z_][A-Za-z0-9_]*$").match(name).hasMatch() &&
            !name.startsWith("lc_user_"))
            finalModules[name] = row;
    }
    for (const auto &module : finalModules) {
        const auto name = module["name"].toString();
        if (!wanted.isEmpty() && name != wanted)
            continue;
        namedModuleActive = true;
        if (!query.isEmpty() && !name.contains(query, Qt::CaseInsensitive) &&
            !module["entries"].toObject().keys().join(' ').contains(query, Qt::CaseInsensitive))
            continue;
        const auto address = quint64(module["address"].toDouble());
        const auto size = quint64(module["size"].toDouble());
        bool permanent = classes && size && address >= classes->layout.indexBase &&
                         address + size <= classes->layout.end;
        if (permanent) {
            const auto artifact =
                module.contains("patchId") ? "lc_user_" + module["patchId"].toString() : name;
            QFile binary(QDir(directory.path()).filePath(artifact + ".bin"));
            const auto offset = classes->dataRomOffset + address - classes->layout.indexBase;
            permanent = binary.open(QIODevice::ReadOnly) &&
                        binary.readAll() == rom.bytes().mid(qsizetype(offset), qsizetype(size));
        }
        if (residency == "permanent" && !permanent)
            continue;
        if (residency != "any" && residency != "permanent")
            continue;
        QJsonObject lifetime{{"status", permanent ? "verified" : "not-classified"}};
        if (permanent) {
            lifetime["kind"] = "permanent-class-payload";
            lifetime["loadedBy"] = "lc_boot_classes";
            lifetime["load"] = "DMA before the first main-heap initialization";
            lifetime["retainedBy"] = "lc_heap_reset reserves the payload through its declared end";
            lifetime["romOffset"] =
                qint64(classes->dataRomOffset + address - classes->layout.indexBase);
            lifetime["ramAddress"] = qint64(address);
            lifetime["payloadRamEnd"] = qint64(classes->layout.end);
            lifetime["evidence"] = strings({"reference/editor/rebuild/class_runtime.cpp",
                                            "game/classes/class-runtime.c",
                                            "reference/editor/engine/class_data.cpp"});
        } else {
            lifetime["reason"] = "This inventory identifies a compiled module, but does not "
                                 "establish its overlay/load lifetime. Read its feature builder "
                                 "and callers before choosing a hook.";
        }
        QJsonObject choice{
            {"module", name},
            {"method", "patch.put"},
            {"language", "c"},
            {"status", "available-module-replacement"},
            {"address", qint64(address)},
            {"emittedBytes", qint64(size)},
            {"preserveEntries", QJsonArray::fromStringList(module["entries"].toObject().keys())},
            {"expectedSourceSha256", module["originalSourceSha256"]},
            {"lifetime", lifetime},
            {"sizeModel", permanent ? "relocated-with-feature-owner" : "feature-builder-constrained"},
            {"capacityStatus", "requires-candidate-build"}};
        if (request["details"].toBool(false) || !wanted.isEmpty()) {
            choice["source"] = module["source"];
            choice["entries"] = module["entries"];
            choice["bindings"] = module["bindings"];
            choice["headers"] = module["headers"];
        }
        if (module.contains("patchId"))
            choice["activePatchId"] = module["patchId"];
        choices.append(choice);
    }

    QJsonObject selection{
        {"status", choices.isEmpty() ? "no-compatible-active-module" : "available"}};
    if (!wanted.isEmpty() && !namedModuleActive)
        selection = unsupported(
            "inactive-module",
            "The requested module is not built by this project's active features.",
            strings({"An active feature builder that owns, loads and links the module"}));
    else if (residency != "any" && residency != "permanent")
        selection = unsupported("unverified-residency",
                                "This request's load lifetime has no verified generic allocation "
                                "contract; use residency:\"permanent\" or allocation:\"expansionPak\".",
                                strings({"A qualified loader and RAM lifetime",
                                         "A conflict-checked ROM/RAM allocation"}));
    else if (residency == "permanent" && choices.isEmpty())
        selection = unsupported(
            "no-active-permanent-module",
            "No matching active module is inside this build's authenticated permanent payload. "
            "You can allocate new permanent code and C state in 0x80500000..0x807dffff via "
            "patch.put with allocation:\"expansionPak\".",
            strings({"An applicable active permanent feature module"}));

    const qint64 usedExpRam = userExt ? qint64(userExt->totalRamBytes()) : 0;
    const qint64 availExpRam = qint64(UserExtensionPlacement::ramCapacity) - usedExpRam;
    const qint64 alignedRomEnd =
        (std::max<qint64>(0x2800000LL, build.image.size()) + 15LL) & ~15LL;
    const qint64 availCartRom = std::max<qint64>(0, 0x4000000LL - alignedRomEnd);

    QJsonArray activeExpModules;
    for (const auto &m : userExtBuild.modules) {
        QJsonObject entriesObj, symbolsObj;
        for (auto it = m.entries.cbegin(); it != m.entries.cend(); ++it)
            entriesObj[it.key()] = qint64(it.value());
        for (auto it = m.symbols.cbegin(); it != m.symbols.cend(); ++it)
            symbolsObj[it.key()] = qint64(it.value());
        activeExpModules.append(QJsonObject{
            {"id", m.id},
            {"language", m.language},
            {"address", qint64(m.address)},
            {"addressHex", QString("0x%1").arg(m.address, 8, 16, QChar('0'))},
            {"loadBytes", qint64(m.loadBytes)},
            {"bssBytes", qint64(m.bssBytes)},
            {"entries", entriesObj},
            {"exportedSymbols", symbolsObj}});
    }

    const quint32 classStart = classes ? classes->layout.indexBase : 0x80400000U;
    const quint32 classEnd = classes ? classes->layout.end : 0x80400000U;
    const quint32 arenaCeil =
        (classes && classes->layout.indexBase > 0x80243db0U &&
         classes->layout.indexBase < 0x80400000U)
            ? classes->layout.indexBase
            : 0x80400000U;
    const QJsonObject memoryMap{
        {"base4MiB",
         QJsonObject{
             {"ramStart", qint64(0x80000000U)},
             {"ramEnd", qint64(0x80400000U)},
             {"summary",
              "Retail 4 MiB RDRAM: permanent kernel/boot (0x80070000..0x80190F10), mutually "
              "exclusive gameplay overlays (0x801BA710..0x80243DB0), contiguous dynamic Arena 0 "
              "(0x80243DB0..arenaCeiling, or 0x801BA710..arenaCeiling during ovl_15), optional 4 MiB "
              "shiftable overflow stacked below permanent class data, and relocated permanent class "
              "payload flush at top of 4 MiB (lc_class_data_start..0x80400000)."},
             {"arenaCeiling", qint64(arenaCeil)},
             {"relocatedClassPayloadStart", qint64(classStart)},
             {"relocatedClassPayloadEnd", qint64(classEnd)}}},
        {"editorToolsExpansion",
         QJsonObject{{"ramStart", qint64(0x80400000U)},
                     {"ramEnd", qint64(0x80500000U)},
                     {"summary",
                      "Reserved for optional built-in editor tools (Chaos Counter 0x80420000, High "
                      "Attack 0x80440000, Animation Override 0x80460000, Luck 0x80480000, "
                      "Alignment 0x804A0000, Reserve XP 0x804C0000)."}}},
        {"userExpansionPak",
         QJsonObject{{"ramStart", qint64(UserExtensionPlacement::ramBase)},
                     {"ramStartHex", QStringLiteral("0x80500000")},
                     {"ramEnd", qint64(UserExtensionPlacement::ramEnd)},
                     {"ramEndHex", QStringLiteral("0x807e0000")},
                     {"capacityBytes", qint64(UserExtensionPlacement::ramCapacity)},
                     {"usedBytes", usedExpRam},
                     {"availableBytes", availExpRam},
                     {"descriptorRomOffset", UserExtensionPlacement::descriptorOffset},
                     {"descriptorRomOffsetHex", QStringLiteral("0x027c5b00")},
                     {"availableCartridgeRomBytes", availCartRom},
                     {"requiresExpansionPak", true},
                     {"activeModules", activeExpModules}}}};

    const QJsonObject allocation =
        project.rom().revision() == 0
            ? QJsonObject{
                  {"status", "available"},
                  {"method", "patch.put"},
                  {"allocation", "expansionPak"},
                  {"languages", strings({"c", "asm"})},
                  {"ramBase", qint64(UserExtensionPlacement::ramBase)},
                  {"ramBaseHex", QStringLiteral("0x80500000")},
                  {"ramEnd", qint64(UserExtensionPlacement::ramEnd)},
                  {"ramEndHex", QStringLiteral("0x807e0000")},
                  {"capacityBytes", qint64(UserExtensionPlacement::ramCapacity)},
                  {"availableBytes", availExpRam},
                  {"availableCartridgeRomBytes", availCartRom},
                  {"requiresExpansionPak", true},
                  {"loader",
                   "Cold-boot DMA via LC06UEXT (z64 0x27c5b00) in lc_boot_classes; invalidates "
                   "I-cache/D-cache and zeroes .bss once before first heap init."},
                  {"crossLinking",
                   "All non-static C functions/globals and .globl ASM symbols in enabled "
                   "allocation:\"expansionPak\" patches are automatically bound for in-place "
                   "C/ASM hooks."}}
            : unsupported("unsupported-revision",
                          "User Expansion Pak modules require a US Rev 0 input ROM.",
                          strings({"US Rev 0 source ROM"}));

    QJsonArray items;
    for (int i = start; i < choices.size() && items.size() < limit; ++i)
        items.append(choices[i]);
    QJsonObject result{
        {"operation", "extension.options"},
        {"selection", selection},
        {"modules", items},
        {"total", choices.size()},
        {"start", start},
        {"limit", limit},
        {"hasMore", start + items.size() < choices.size()},
        {"newAllocation", allocation},
        {"memoryMap", memoryMap},
        {"mutated", false},
        {"requirements",
         strings({"For allocation:\"expansionPak\", write C/ASM functions and .rodata/.data/.bss "
                  "state, then hook retail sites with tiny in-place jal/j patches.",
                  "Target consoles/emulators must enable 8 MiB RDRAM (Expansion Pak) when "
                  "allocation:\"expansionPak\" is used.",
                  "Permanent Expansion Pak code must only call overlay symbols when that overlay "
                  "is guaranteed resident at the call site.",
                  "For module replacements, preserve every original public entry and calling "
                  "convention.",
                  "Use patch.check and routine.check (useProjectBuild:true) before game testing."})},
        {"verification", "A normal rebuild and descriptor validation ran; no game execution ran."},
        {"notes",
         strings({"4 MiB retail compatibility: keep edits inside structured domains, in-place C/ASM "
                  "owners, or active permanent class modules.",
                  "8 MiB Expansion Pak: use patch.put with allocation:\"expansionPak\" for large "
                  "new C functions, lookup tables, or persistent mutable structs/arrays.",
                  "Inspect --build-plan to verify requiresExpansionPak and exact step ownership."})}};
    if (request.contains("hook") || request["newStorage"].toBool(false))
        result["requestedExtension"] = allocation;
    if (request.contains("requiredBytes")) {
        const qint64 reqBytes = qint64(request["requiredBytes"].toDouble());
        result["requiredBytes"] = request["requiredBytes"];
        result["fitsExpansionPak"] = reqBytes <= availExpRam && reqBytes <= availCartRom;
        result["capacityCheck"] =
            reqBytes <= availExpRam
                ? QString("Fits in User Expansion Pak arena (%1 bytes available in "
                          "0x80500000..0x807dffff).")
                      .arg(availExpRam)
                : QString("Exceeds User Expansion Pak capacity (%1 bytes available).").arg(availExpRam);
    }
    return result;
}
} // namespace lordly
