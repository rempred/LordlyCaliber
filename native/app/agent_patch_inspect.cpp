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
             : "fixed allocation: source validation, compile, entry placement, "
               "capacity and loaded-ROM digest; export checks composition, ownership and loading"},
        {"tailPolicy", isModule || isExpPak ? "managed" : (padNop ? "zero-nop-pad" : "preserve")},
        {"sourceMappingAvailable", false}};

    QJsonObject prepared = inputPatch;
    bool missingExpectedSha = false;
    if (!isModule && !isExpPak) {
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
        validateUserPatches(QJsonArray{p});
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
                Project candidate = *project;
                auto patches = candidate.codePatches();
                auto enabledPatch = p;
                enabledPatch["enabled"] = true;
                int idx = 0;
                while (idx < patches.size() && patches[idx].toObject()["id"] != p["id"])
                    ++idx;
                if (idx == patches.size())
                    patches.append(enabledPatch);
                else
                    patches[idx] = enabledPatch;
                candidate.setCodePatches(patches);

                QJsonArray modules, steps;
                const auto buildDir = QDir(directory).filePath("module-build");
                QDir().mkpath(buildDir);
                rebuild(candidate, tools, buildDir, {}, &modules, &steps);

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
            QMap<QString, quint32> priorSymbols;
            quint32 targetAddress = UserExtensionPlacement::ramBase;
            if (project) {
                QJsonArray otherExpPatches;
                for (const auto &v : project->codePatches()) {
                    const auto other = v.toObject();
                    if (other["id"] != p["id"] && other["enabled"].toBool(true) &&
                        isExpansionPakPatch(other))
                        otherExpPatches.append(other);
                }
                if (!otherExpPatches.isEmpty()) {
                    const auto prior = buildUserExpansionPak(
                        otherExpPatches, compiler, QDir(directory).filePath("prior-exp"));
                    priorSymbols = prior.exportedSymbols;
                    targetAddress = UserExtensionPlacement::ramBase +
                                    quint32(prior.payload.size()) +
                                    ((prior.bssBytes + 15U) & ~15U);
                }
            }
            const auto module =
                compileUserPatch(p, compiler, directory, priorSymbols, targetAddress);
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
                qint64(UserExtensionPlacement::ramEnd) -
                qint64(targetAddress + quint32(installed.size()) + module.bssBytes);
            result["preflightPassed"] = rom.revision() == 0;
            result["status"] = rom.revision() == 0 ? "preflightPassed" : "unsupportedRevision";
            diagnostic("info", "allocation",
                       "Loaded once at cold boot via LC06UEXT (0x27c5b00) into 0x80500000+ RDRAM. "
                       "All public functions and globals in exportedSymbols are automatically "
                       "bound for in-place C and assembly hooks. Requires 8 MiB Expansion Pak.");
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
            const auto baselineMatches =
                !missingExpectedSha && inRange &&
                digest == p["expectedSha256"].toString().toLatin1().toLower();
            const auto requiresContext = !p["after"].toString().isEmpty();
            result["baselineBytesMatch"] = baselineMatches;
            result["requiresExportContext"] = requiresContext;
            if (!digest.isEmpty())
                result["baselineSha256"] = QString::fromLatin1(digest);
            if (missingExpectedSha)
                diagnostic("warning", "baseline",
                           "expectedSha256 was omitted. Copy baselineSha256 into expectedSha256 or "
                           "pass autoExpectedSha256:true in patch.put.");
            else if (requiresContext)
                diagnostic("warning", "baseline",
                           "The expected digest applies after another export step. This command "
                           "compares the loaded ROM only; export must check the composed bytes.");
            else if (!baselineMatches)
                diagnostic("error", "baseline",
                           inRange ? "The loaded ROM allocation does not match expectedSha256."
                                   : "The allocation extends beyond the loaded ROM.");
            stage = "compile";
            QMap<QString, quint32> extSymbols;
            if (project && hasEnabledExpansionPakPatches(project->codePatches())) {
                extSymbols =
                    buildUserExpansionPak(project->codePatches(), compiler,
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
            result["preflightPassed"] = baselineMatches && !requiresContext;
            result["status"] = missingExpectedSha ? "missingExpectedSha256"
                               : requiresContext  ? "requiresExportContext"
                               : baselineMatches  ? "preflightPassed"
                                                  : "baselineMismatch";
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
