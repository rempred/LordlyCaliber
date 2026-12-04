#include "app/agent_patch_inspect.h"
#include "app/agent_disassembly.h"
#include "app/agent_xrefs.h"
#include "rebuild/user_patches.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <algorithm>
#include <cmath>

namespace lordly {
namespace {
qint64 parseNumber(const QJsonValue &v) {
    if (v.isDouble())
        return v.toInteger();
    if (v.isString()) {
        bool ok = false;
        const auto s = v.toString().trimmed();
        const qulonglong n = s.toULongLong(&ok, s.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
        if (ok)
            return qint64(n);
    }
    return 0;
}
} // namespace

QJsonObject inspectAgentPatch(const QJsonObject &p, const Compiler &compiler,
                              const QString &directory, const Rom &rom, const Project *project,
                              const QString &tools, const AgentSymbolIndex *symbols) {
    QJsonArray diagnostics;
    const auto diagnostic = [&](const QString &severity, const QString &stage,
                                const QString &message) {
        diagnostics.append(
            QJsonObject{{"severity", severity}, {"stage", stage}, {"message", message}});
    };
    QJsonObject result{{"schemaVersion", 1},
                       {"id", p["id"]},
                       {"language", p["language"]},
                       {"compiled", false},
                       {"fits", false},
                       {"preflightPassed", false},
                       {"behaviorVerified", false},
                       {"preflightScope",
                        p.contains("module")
                            ? "managed build module: active feature builder compile, source digest, "
                              "entry preservation and export composition in temporary storage"
                            : "single fixed allocation: source validation, compile, entry placement, "
                              "capacity and loaded-ROM digest; export must check composition, "
                              "ownership and loading"},
                       {"tailPolicy", p.contains("module") ? "managed" : "preserve"},
                       {"sourceMappingAvailable", false}};
    QString stage = "validation";
    try {
        validateUserPatches(QJsonArray{p});
        if (p.contains("module")) {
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
                    const QString artifactBase =
                        "lc_user_" + p["id"].toString();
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
        } else {
            const auto capacity = parseNumber(p["size"]);
            const auto offset = parseNumber(p["offset"]);
            const auto address = quint32(parseNumber(p["address"]));
            result["capacityBytes"] = capacity;
            result["offset"] = offset;
            result["address"] = qint64(address);
            result["enabled"] = p["enabled"].toBool(true);
            result["expectedSha256"] = p["expectedSha256"];
            result["sourceSha256"] =
                QString::fromLatin1(sha256(p["source"].toString().toUtf8()));
            const auto inRange = offset + capacity <= rom.bytes().size();
            const auto digest =
                inRange ? sha256(rom.bytes().mid(offset, capacity)) : QByteArray{};
            const auto baselineMatches =
                inRange && digest == p["expectedSha256"].toString().toLatin1().toLower();
            const auto requiresContext = !p["after"].toString().isEmpty();
            result["baselineBytesMatch"] = baselineMatches;
            result["requiresExportContext"] = requiresContext;
            if (!digest.isEmpty())
                result["baselineSha256"] = QString::fromLatin1(digest);
            if (requiresContext)
                diagnostic("warning", "baseline",
                           "The expected digest applies after another export step. This command "
                           "compares the loaded ROM only; export must check the composed bytes.");
            else if (!baselineMatches)
                diagnostic("error", "baseline",
                           inRange ? "The loaded ROM allocation does not match expectedSha256."
                                   : "The allocation extends beyond the loaded ROM.");
            stage = "compile";
            const auto module = compileUserPatch(p, compiler, directory);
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
            result["fits"] = true;
            result["installedBytes"] = qint64(installed.size());
            result["preservedTailBytes"] = capacity - installed.size();
            result["headroomBytes"] = capacity - installed.size();
            result["paddingTrimmedBytes"] = qint64(module.bytes.size() - installed.size());
            result["preflightPassed"] = baselineMatches && !requiresContext;
            result["status"] = requiresContext ? "requiresExportContext"
                               : baselineMatches ? "preflightPassed"
                                                 : "baselineMismatch";
            if (installed.size() < capacity)
                diagnostic("info", "fit",
                           "Only emitted bytes are replaced. The remaining allocation tail keeps "
                           "its existing ROM bytes; pad explicitly if needed.");
        }
    } catch (const std::exception &e) {
        result["status"] = stage + "Failed";
        diagnostic("error", stage, QString::fromUtf8(e.what()));
    }
    QJsonArray artifacts;
    if (result["compiled"].toBool() || stage == "compile" || stage == "fit") {
        const auto subPath = p.contains("module") ? QString("module-build")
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
