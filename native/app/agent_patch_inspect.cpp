#include "app/agent_patch_inspect.h"
#include "app/agent_disassembly.h"
#include "app/agent_xrefs.h"
#include "engine/user_extension.h"
#include "rebuild/user_patches.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <algorithm>
#include <cmath>

namespace lordly {

QJsonObject inspectAgentPatch(const QJsonObject &inputPatch, const Compiler &compiler,
                              const QString &directory, const Rom &rom, const Project *project,
                              const QString &tools, const AgentSymbolIndex *symbols) {
    QJsonArray diagnostics;
    const auto diagnostic = [&](const QString &severity, const QString &stage,
                                const QString &message) {
        diagnostics.append(
            QJsonObject{{"severity", severity}, {"stage", stage}, {"message", message}});
    };
    const bool isModule = inputPatch.contains("module");
    const bool isExpPak = isExpansionPakPatch(inputPatch);
    const bool isData = isDataPatch(inputPatch);
    const bool isTail = isRomTailPatch(inputPatch);
    const bool padNop = inputPatch["padWithNop"].toBool(false);
    QJsonObject result{
        {"schemaVersion", 1},
        {"id", inputPatch["id"]},
        {"language", inputPatch["language"]},
        {"compiled", false},
        {"fits", false},
        {"preflightPassed", false},
        {"behaviorVerified", false},
        {"preflightScope",
         isModule
             ? "managed build module: active feature builder compile, source digest, "
               "entry preservation and export composition in temporary storage"
         : isExpPak
             ? "User Expansion Pak module (0x80500000..0x807dffff): compile/link .text+.rodata+.data+.bss, "
               "capacity check and public symbol export; requires 8 MiB Expansion Pak"
         : isTail
             ? "cart-tail data allocation (0x2800000..0x4000000): payload materialization, "
               "container codec check, and repoint site verification"
         : isData
             ? "ROM data/container patch: byte/struct/container materialization, slot capacity, "
               "loaded-ROM digest, and span ownership check"
             : "fixed allocation: source validation, compile, entry placement, "
               "capacity and loaded-ROM digest; export checks composition, ownership and loading"},
        {"tailPolicy", isModule || isExpPak || isTail ? "managed" : (padNop ? "zero-nop-pad" : "preserve")},
        {"sourceMappingAvailable", false}};

    QJsonObject prepared = inputPatch;
    bool missingExpectedSha = false;
    if (!isModule && !isExpPak && !isTail) {
        const qint64 offset = parsePatchInteger(prepared.value("offset"), -1);
        const qint64 capacity = parsePatchInteger(prepared.value("size"), -1);
        if (offset >= 0 && capacity > 0 && offset + capacity <= rom.bytes().size()) {
            const QString baseSha =
                QString::fromLatin1(sha256(rom.bytes().mid(qsizetype(offset), qsizetype(capacity))));
            result["baselineSha256"] = baseSha;
            if (prepared.value("autoExpectedSha256").toBool(false)) {
                prepared["expectedSha256"] = baseSha;
            } else if (!prepared.contains("expectedSha256") ||
                       prepared.value("expectedSha256").toString().trimmed().isEmpty()) {
                missingExpectedSha = true;
                prepared["expectedSha256"] = baseSha;
            }
        }
    }
    prepared.remove("autoExpectedSha256");
    const QJsonObject p = prepared;

    QString stage = "validation";
    try {
        auto patches = project ? project->codePatches() : QJsonArray{};
        auto enabled = p;
        enabled["enabled"] = true;
        putUserPatch(patches, enabled);
        validateUserPatches(patches);
        const auto buildDir = QDir(directory).filePath("module-build");
        const auto checkExport = [&](QJsonArray &modules, QJsonArray &steps) {
            if (!project || tools.isEmpty())
                throw Error("Checking export dependencies requires a project and toolchain");
            Project candidate = *project;
            candidate.setCodePatches(patches);
            QDir().mkpath(buildDir);
            rebuild(candidate, tools, buildDir, {}, &modules, &steps);
        };
        if (isModule) {
            const QString modName = p["module"].toString();
            result["module"] = modName;
            result["enabled"] = p["enabled"].toBool(true);
            result["expectedSourceSha256"] = p["expectedSourceSha256"];
            result["sourceSha256"] =
                QString::fromLatin1(sha256(p["source"].toString().toUtf8()));
            if (!project || tools.isEmpty()) {
                result["status"] = "requiresBuildContext";
                diagnostic("error", stage,
                           "Build-module replacements require an active project and toolchain "
                           "context.");
            } else {
                stage = "compile";
                QJsonArray modules, steps;
                checkExport(modules, steps);

                QJsonObject matchedModule;
                for (const auto &mv : modules) {
                    const auto m = mv.toObject();
                    if (m["name"].toString() == modName)
                        matchedModule = m;
                }
                if (matchedModule.isEmpty()) {
                    result["status"] = "inactiveModule";
                    diagnostic("error", "validation",
                               "The requested module (" + modName +
                                   ") is not built by this project's active features.");
                } else {
                    const quint32 address = quint32(matchedModule["address"].toInteger());
                    const qint64 emitted = matchedModule["size"].toInteger();
                    result["compiled"] = true;
                    result["fits"] = true;
                    result["preflightPassed"] = true;
                    result["status"] = "preflightPassed";
                    result["address"] = qint64(address);
                    result["emittedBytes"] = emitted;
                    result["installedBytes"] = emitted;
                    result["entries"] = matchedModule["entries"].toObject();
                    const QString artifactBase = "lc_user_" + p["id"].toString();
                    QFile binFile(QDir(buildDir).filePath(artifactBase + ".bin"));
                    if (!binFile.exists())
                        binFile.setFileName(QDir(buildDir).filePath(modName + ".bin"));
                    if (binFile.open(QIODevice::ReadOnly)) {
                        const QByteArray binBytes = binFile.readAll();
                        result["candidateSha256"] = QString::fromLatin1(sha256(binBytes));
                        constexpr qsizetype maxWords = 4096;
                        const qsizetype words = binBytes.size() / 4;
                        const auto decoded = disassembleGameBlock(
                            binBytes, 0, std::min(words, maxWords) * 4, address, true, symbols);
                        QJsonArray instructions;
                        for (const auto &ins : decoded)
                            instructions.append(ins.json(true));
                        result["instructions"] = instructions;
                        result["instructionWordCount"] = qint64(words);
                        result["disassemblyTruncated"] = words > maxWords;
                    }
                }
            }
        } else if (isExpPak) {
            result["allocation"] = QStringLiteral("expansionPak");
            result["requiresExpansionPak"] = true;
            result["enabled"] = p["enabled"].toBool(true);
            result["sourceSha256"] =
                QString::fromLatin1(sha256(p["source"].toString().toUtf8()));
            stage = "compile";
            const auto build = buildUserExpansionPak(patches, compiler, directory);
            const auto entry = std::find_if(build.modules.cbegin(), build.modules.cend(),
                [&](const auto &item) { return item.id == p["id"].toString(); });
            if (entry == build.modules.cend())
                throw Error("Expansion Pak candidate was not placed");
            const auto targetAddress = entry->address;
            CompiledModule module;
            module.address = targetAddress;
            module.bytes = build.payload.mid(targetAddress - UserExtensionPlacement::ramBase, entry->loadBytes);
            module.bssBytes = entry->bssBytes;
            module.entries = entry->entries;
            module.symbols = entry->symbols;
            result["compiled"] = true;
            result["address"] = qint64(module.address);
            result["addressHex"] = QString("0x%1").arg(module.address, 8, 16, QChar('0'));
            result["emittedBytes"] = qint64(module.bytes.size());
            result["bssBytes"] = qint64(module.bssBytes);
            result["totalRamBytes"] = qint64(module.bytes.size()) + qint64(module.bssBytes);
            result["capacityBytes"] = qint64(UserExtensionPlacement::ramEnd - targetAddress);
            result["candidateSha256"] = QString::fromLatin1(sha256(module.bytes));
            QJsonObject entries, exported;
            for (auto it = module.entries.cbegin(); it != module.entries.cend(); ++it)
                entries[it.key()] = qint64(it.value());
            for (auto it = module.symbols.cbegin(); it != module.symbols.cend(); ++it)
                exported[it.key()] = qint64(it.value());
            result["entries"] = entries;
            result["exportedSymbols"] = exported;
            constexpr qsizetype maxWords = 4096;
            const auto words = module.bytes.size() / 4;
            const auto decoded = disassembleGameBlock(module.bytes, 0, std::min(words, maxWords) * 4,
                                                      module.address, true, symbols);
            QJsonArray instructions;
            for (const auto &ins : decoded)
                instructions.append(ins.json(true));
            result["instructions"] = instructions;
            result["instructionWordCount"] = qint64(words);
            result["disassemblyTruncated"] = words > maxWords;
            stage = "fit";
            const auto installed = fitUserPatch(p, module);
            result["fits"] = true;
            result["installedBytes"] = qint64(installed.size());
            result["remainingExpansionPakBytes"] =
                qint64(UserExtensionPlacement::ramCapacity) - build.payload.size() - build.bssBytes;
            result["preflightPassed"] = rom.revision() == 0;
            result["status"] = rom.revision() == 0 ? "preflightPassed" : "unsupportedRevision";
            diagnostic("info", "allocation",
                       "Loaded once at cold boot via LC06UEXT (0x27c5b00) into 0x80500000+ RDRAM. "
                       "All public functions and globals in exportedSymbols are automatically "
                       "bound for in-place C and assembly hooks. Requires 8 MiB Expansion Pak.");
        } else if (isData) {
            result["enabled"] = p["enabled"].toBool(true);
            if (p.contains("container"))
                result["container"] = p["container"];
            stage = "compile";
            const auto payload = materializeDataPatchBytes(p, rom);
            result["compiled"] = true;
            result["emittedBytes"] = qint64(payload.size());
            result["candidateSha256"] = QString::fromLatin1(sha256(payload));
            result["hexPreview"] = QString::fromLatin1(payload.left(64).toHex());
            if (isTail) {
                result["allocation"] = "romTail";
                stage = "repoint";
                if (project && !tools.isEmpty()) {
                    QJsonArray modules, steps;
                    checkExport(modules, steps);
                    for (const auto &step : steps) {
                        const auto info = step.toObject();
                        if (info["name"] != "user-" + p["id"].toString())
                            continue;
                        const auto ranges = info["writtenRanges"].toArray();
                        if (!ranges.isEmpty()) {
                            const auto start = ranges.last().toObject()["offset"].toInteger();
                            result["estimatedRomOffset"] = (std::max<qint64>(0x2800000, start) + 15) & ~qint64(15);
                        }
                    }
                } else {
                    if (!p["after"].toString().isEmpty() || patches.size() > 1)
                        throw Error("Checking ordered ROM tail placement requires export context");
                    auto image = rom.bytes();
                    result["estimatedRomOffset"] = appendRomTailPatch(image, p, payload);
                }
                result["fits"] = true;
                result["preflightPassed"] = true;
                result["status"] = "preflightPassed";
            } else {
                const qint64 offset = parsePatchInteger(p["offset"]);
                const qint64 capacity = parsePatchInteger(p["size"]);
                result["offset"] = offset;
                result["capacityBytes"] = capacity;
                const bool inRange = offset + capacity <= rom.bytes().size();
                const auto digest =
                    inRange ? sha256(rom.bytes().mid(qsizetype(offset), qsizetype(capacity)))
                            : QByteArray{};
                const bool baselineMatches =
                    !missingExpectedSha && userPatchBytesMatch(p, rom.bytes());
                result["baselineBytesMatch"] = baselineMatches;
                if (!digest.isEmpty())
                    result["baselineSha256"] = QString::fromLatin1(digest);
                QJsonArray protectedConflicts;
                auto checkSpanCatalog = [&](const QString &resPath, const QString &kindLabel) {
                    QFile f(resPath);
                    if (!f.open(QIODevice::ReadOnly))
                        return;
                    const auto doc = QJsonDocument::fromJson(f.readAll()).object();
                    for (const auto &sv : doc["spans"].toArray()) {
                        const auto sp = sv.toObject();
                        const qint64 sStart = sp["start"].toInteger();
                        const qint64 sEnd = sStart + sp["size"].toInteger();
                        if (offset < sEnd && sStart < offset + capacity)
                            protectedConflicts.append(QJsonObject{
                                {"kind", kindLabel},
                                {"name", sp["name"].toString()},
                                {"start", sStart},
                                {"end", sEnd},
                                {"startHex", QString("0x%1").arg(sStart, 0, 16)},
                                {"endHex", QString("0x%1").arg(sEnd, 0, 16)}});
                    }
                    for (const auto &cv : doc["claims"].toArray()) {
                        const auto cl = cv.toObject();
                        const qint64 cStart = cl["start"].toInteger();
                        const qint64 cEnd = cl["end"].toInteger();
                        if (offset < cEnd && cStart < offset + capacity)
                            protectedConflicts.append(QJsonObject{
                                {"kind", kindLabel},
                                {"group", cl["group"].toString()},
                                {"name", cl["name"].toString()},
                                {"start", cStart},
                                {"end", cEnd},
                                {"startHex", QString("0x%1").arg(cStart, 0, 16)},
                                {"endHex", QString("0x%1").arg(cEnd, 0, 16)}});
                    }
                };
                checkSpanCatalog(":/game/scenarios/world-owners.json", "authenticatedReader");
                checkSpanCatalog(":/game/scenarios/resource-owners.json", "authenticatedReader");
                checkSpanCatalog(":/generated/export-owners.json", "exportOwner");
                result["protectedSpanConflicts"] = protectedConflicts;
                const bool fits = payload.size() <= capacity;
                result["fits"] = fits;
                result["installedBytes"] = qint64(payload.size());
                result["overageBytes"] = std::max<qint64>(0, payload.size() - capacity);
                const bool requiresContext = !p["after"].toString().isEmpty();
                result["requiresExportContext"] = requiresContext;
                if (requiresContext && fits && !missingExpectedSha) {
                    stage = "baseline";
                    QJsonArray modules, steps;
                    checkExport(modules, steps);
                    result["exportContextVerified"] = true;
                }
                const bool ok = fits && !missingExpectedSha &&
                                (baselineMatches || result["exportContextVerified"].toBool());
                result["preflightPassed"] = ok;
                result["status"] = !fits                 ? "exceedsAllocation"
                                   : missingExpectedSha  ? "missingExpectedDigest"
                                   : !ok                 ? "baselineMismatch"
                                                         : "preflightPassed";
            }
        } else {
            const auto capacity = parsePatchInteger(p["size"]);
            const auto offset = parsePatchInteger(p["offset"]);
            const auto address = quint32(parsePatchInteger(p["address"]));
            result["capacityBytes"] = capacity;
            result["offset"] = offset;
            result["address"] = qint64(address);
            result["enabled"] = p["enabled"].toBool(true);
            if (!missingExpectedSha)
                result["expectedSha256"] = p["expectedSha256"];
            result["sourceSha256"] =
                QString::fromLatin1(sha256(p["source"].toString().toUtf8()));
            const auto inRange = offset + capacity <= rom.bytes().size();
            const auto digest =
                inRange ? sha256(rom.bytes().mid(offset, capacity)) : QByteArray{};
            bool baselineMatches = !missingExpectedSha && userPatchBytesMatch(p, rom.bytes());
            QJsonObject sectionMatches;
            for (const auto &part : p["dataParts"].toArray()) {
                const auto span = part.toObject();
                const auto section = span["section"].toString();
                const bool matches = userPatchBytesMatch(span, rom.bytes());
                sectionMatches[section] = matches;
                baselineMatches &= matches;
                if (!matches && p["after"].toString().isEmpty())
                    diagnostic("error", "baseline", "Loaded ROM digest mismatch for " + section);
            }
            if (!sectionMatches.isEmpty())
                result["dataSectionBaselineMatches"] = sectionMatches;
            const auto requiresContext = !p["after"].toString().isEmpty();
            result["baselineBytesMatch"] = baselineMatches;
            result["requiresExportContext"] = requiresContext;
            if (!digest.isEmpty())
                result["baselineSha256"] = QString::fromLatin1(digest);
            {
                QJsonArray protectedConflicts;
                auto checkSpanCatalog = [&](const QString &resPath, const QString &kindLabel) {
                    QFile f(resPath);
                    if (!f.open(QIODevice::ReadOnly))
                        return;
                    const auto doc = QJsonDocument::fromJson(f.readAll()).object();
                    for (const auto &sv : doc["spans"].toArray()) {
                        const auto sp = sv.toObject();
                        const qint64 sStart = sp["start"].toInteger();
                        const qint64 sEnd = sStart + sp["size"].toInteger();
                        if (offset < sEnd && sStart < offset + capacity) {
                            protectedConflicts.append(QJsonObject{
                                {"kind", kindLabel},
                                {"name", sp["name"].toString()},
                                {"start", sStart},
                                {"end", sEnd},
                                {"startHex", QString("0x%1").arg(sStart, 0, 16)},
                                {"endHex", QString("0x%1").arg(sEnd, 0, 16)}});
                        }
                    }
                    for (const auto &cv : doc["claims"].toArray()) {
                        const auto cl = cv.toObject();
                        const qint64 cStart = cl["start"].toInteger();
                        const qint64 cEnd = cl["end"].toInteger();
                        if (offset < cEnd && cStart < offset + capacity) {
                            protectedConflicts.append(QJsonObject{
                                {"kind", kindLabel},
                                {"group", cl["group"].toString()},
                                {"name", cl["name"].toString()},
                                {"start", cStart},
                                {"end", cEnd},
                                {"startHex", QString("0x%1").arg(cStart, 0, 16)},
                                {"endHex", QString("0x%1").arg(cEnd, 0, 16)}});
                        }
                    }
                };
                checkSpanCatalog(":/game/scenarios/world-owners.json", "authenticatedReader");
                checkSpanCatalog(":/game/scenarios/resource-owners.json", "authenticatedReader");
                checkSpanCatalog(":/generated/export-owners.json", "exportOwner");
                result["protectedSpanConflicts"] = protectedConflicts;
                if (!protectedConflicts.isEmpty()) {
                    QStringList labels;
                    for (const auto &pv : protectedConflicts) {
                        const auto po = pv.toObject();
                        const QString nm = po["name"].toString().isEmpty()
                                               ? po["group"].toString()
                                               : po["name"].toString();
                        labels << QString("%1 (%2..%3)")
                                      .arg(nm, po["startHex"].toString(), po["endHex"].toString());
                    }
                    labels.removeDuplicates();
                    diagnostic("warning", "ownership",
                               "Patch overlaps editor-managed or authenticated ROM span(s): " +
                                   labels.mid(0, 6).join(", ") +
                                   ". Prefer structured CLI operations when available, or set "
                                   "\"after\" if composing with an active export step.");
                }
            }
            if (missingExpectedSha)
                diagnostic("warning", "baseline",
                           "expectedSha256 was omitted. Copy baselineSha256 into expectedSha256 or "
                           "pass autoExpectedSha256:true in patch.put.");
            else if (!requiresContext && !baselineMatches)
                diagnostic("error", "baseline",
                           inRange ? "The loaded ROM allocation does not match expectedSha256."
                                   : "The allocation extends beyond the loaded ROM.");
            stage = "compile";
            QMap<QString, quint32> extSymbols;
            if (hasEnabledExpansionPakPatches(patches)) {
                extSymbols =
                    buildUserExpansionPak(patches, compiler,
                                          QDir(directory).filePath("exp-bindings"))
                        .exportedSymbols;
            }
            const auto module = compileUserPatch(p, compiler, directory, extSymbols);
            result["compiled"] = true;
            result["emittedBytes"] = qint64(module.bytes.size());
            result["functionExtentBytes"] = qint64(module.functionExtent);
            result["candidateSha256"] = QString::fromLatin1(sha256(module.bytes));
            result["overageBytes"] = std::max<qint64>(0, module.bytes.size() - capacity);
            QJsonObject entries;
            for (auto it = module.entries.cbegin(); it != module.entries.cend(); ++it)
                entries[it.key()] = qint64(it.value());
            result["entries"] = entries;
            QJsonArray references;
            for (const auto &ref : module.addressReferences)
                references.append(QJsonObject{{"symbol", ref.symbol},
                                              {"highOffset", qint64(ref.highOffset)},
                                              {"lowOffset", qint64(ref.lowOffset)},
                                              {"addend", ref.addend}});
            result["addressReferences"] = references;
            constexpr qsizetype maxWords = 4096;
            const auto words = module.bytes.size() / 4;
            const QString placement =
                symbols ? symbols->placementForRange(offset, capacity, address) : QString{};
            const auto decoded = disassembleGameBlock(
                module.bytes, 0, std::min(words, maxWords) * 4, address, true, symbols, placement);
            QJsonArray instructions;
            for (const auto &ins : decoded)
                instructions.append(ins.json(true));
            result["instructions"] = instructions;
            result["instructionWordCount"] = qint64(words);
            result["disassemblyTruncated"] = words > maxWords;
            if (words > maxWords)
                diagnostic("warning", "disassembly",
                           "Listing limited to the first 4096 words. The retained .bin artifact "
                           "contains the full candidate.");
            stage = "fit";
            const auto installed = fitUserPatch(p, module);
            const auto dataFitted = fitUserPatchDataParts(p, module);
            if (!dataFitted.isEmpty()) {
                QJsonObject dataSizes;
                for (auto it = dataFitted.cbegin(); it != dataFitted.cend(); ++it)
                    dataSizes[it.key()] = it.value().size();
                result["dataSectionBytes"] = dataSizes;
            }
            result["fits"] = true;
            result["installedBytes"] = qint64(installed.size());
            result["preservedTailBytes"] = capacity - installed.size();
            result["headroomBytes"] = capacity - std::min<qint64>(capacity, module.bytes.size());
            result["paddingTrimmedBytes"] =
                std::max<qint64>(0, qint64(module.bytes.size()) - installed.size());
            if (requiresContext && !missingExpectedSha) {
                stage = "baseline";
                QJsonArray modules, steps;
                checkExport(modules, steps);
                result["exportContextVerified"] = true;
            }
            const bool ok = requiresContext ? result["exportContextVerified"].toBool() : baselineMatches;
            result["preflightPassed"] = ok;
            result["status"] = missingExpectedSha ? "missingExpectedSha256"
                               : ok ? "preflightPassed" : "baselineMismatch";
            if (installed.size() < capacity)
                diagnostic("info", "fit",
                           "Only emitted bytes are replaced. The remaining allocation tail keeps "
                           "its existing ROM bytes; pass padWithNop:true to zero-pad trailing words.");
        }
    } catch (const std::exception &e) {
        result["status"] = stage + "Failed";
        diagnostic("error", stage, QString::fromUtf8(e.what()));
    }
    QJsonArray artifacts;
    if (result["compiled"].toBool() || stage == "compile" || stage == "fit") {
        const auto subPath = isModule ? QString("module-build")
                                      : QString("user-patches/" + p["id"].toString());
        const auto dir = QDir(QDir(directory).filePath(subPath));
        for (const auto &info : dir.entryInfoList(QDir::Files, QDir::Name))
            artifacts.append(
                QJsonObject{{"path", info.absoluteFilePath()}, {"bytes", info.size()}});
    }
    result["artifacts"] = artifacts;
    result["diagnostics"] = diagnostics;
    return result;
}
} // namespace lordly
