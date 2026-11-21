#include "app/agent_patch_inspect.h"
#include "app/agent_disassembly.h"
#include "rebuild/user_patches.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <algorithm>

namespace lordly {
QJsonObject inspectAgentPatch(const QJsonObject &p, const Compiler &compiler,
                              const QString &directory, const Rom &rom) {
    QJsonArray diagnostics;
    const auto diagnostic = [&](const QString &severity, const QString &stage,
                                const QString &message) {
        diagnostics.append(QJsonObject{{"severity", severity}, {"stage", stage},
                                        {"message", message}});
    };
    QJsonObject result{{"schemaVersion", 1}, {"id", p["id"]},
                       {"language", p["language"]}, {"compiled", false}, {"fits", false},
                       {"preflightPassed", false}, {"behaviorVerified", false},
                       {"preflightScope", "single fixed allocation: source validation, compile, "
                                          "entry placement, capacity and loaded-ROM digest; "
                                          "export must check composition, ownership and loading"},
                       {"tailPolicy", "preserve"}, {"sourceMappingAvailable", false}};
    QString stage = "validation";
    try {
        validateUserPatches(QJsonArray{p});
        if (p.contains("module")) {
            result["status"] = "requiresBuildContext";
            diagnostic("error", stage,
                       "Build-module replacements require the active export layout and source "
                       "digest checks. Use build-plan or export to compile this module.");
        } else {
            const auto capacity = p["size"].toInteger();
            const auto offset = p["offset"].toInteger();
            const auto address = quint32(p["address"].toInteger());
            result["capacityBytes"] = capacity;
            result["offset"] = offset;
            result["address"] = qint64(address);
            result["enabled"] = p["enabled"].toBool(true);
            result["expectedSha256"] = p["expectedSha256"];
            result["sourceSha256"] = QString::fromLatin1(sha256(p["source"].toString().toUtf8()));
            const auto inRange = offset + capacity <= rom.bytes().size();
            const auto digest = inRange ? sha256(rom.bytes().mid(offset, capacity)) : QByteArray{};
            const auto baselineMatches = inRange && digest ==
                p["expectedSha256"].toString().toLatin1().toLower();
            const auto requiresContext = !p["after"].toString().isEmpty();
            result["baselineBytesMatch"] = baselineMatches;
            result["requiresExportContext"] = requiresContext;
            if (!digest.isEmpty()) result["baselineSha256"] = QString::fromLatin1(digest);
            if (requiresContext)
                diagnostic("warning", "baseline",
                           "The expected digest applies after another export step. This command "
                           "compares the loaded ROM only; export must check the composed bytes.");
            else if (!baselineMatches)
                diagnostic("error", "baseline", inRange
                               ? "The loaded ROM allocation does not match expectedSha256."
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
            // This listing decodes raw candidate words, including assembler
            // expansions and any inline data. It is not a control-flow proof.
            constexpr qsizetype maxWords = 4096;
            const auto words = module.bytes.size() / 4;
            QJsonArray instructions;
            for (qsizetype i = 0; i < std::min(words, maxWords); ++i) {
                const auto relative = i * 4;
                const auto pc = address + quint32(relative);
                const auto word = u32(module.bytes, relative);
                instructions.append(QJsonObject{{"offset", qint64(relative)},
                                                  {"address", qint64(pc)},
                                                  {"word", QString("0x%1").arg(word, 8, 16, QChar('0'))},
                                                  {"instruction", disassembleGameWord(pc, word)}});
            }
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
                                                : baselineMatches ? "preflightPassed" : "baselineMismatch";
            if (installed.size() < capacity)
                diagnostic("info", "fit", "Only emitted bytes are replaced. The remaining "
                           "allocation tail keeps its existing ROM bytes; pad explicitly if needed.");
        }
    } catch (const std::exception &e) {
        result["status"] = stage + "Failed";
        diagnostic("error", stage, QString::fromUtf8(e.what()));
    }
    QJsonArray artifacts;
    // Validation enforces identifier ids before any compiler file is created.
    // Never enumerate a path derived from an unvalidated id.
    if (result["compiled"].toBool() || stage == "compile" || stage == "fit") {
        const auto dir = QDir(QDir(directory).filePath("user-patches/" + p["id"].toString()));
        for (const auto &info : dir.entryInfoList(QDir::Files, QDir::Name))
            artifacts.append(QJsonObject{{"path", info.absoluteFilePath()},
                                          {"bytes", info.size()}});
    }
    result["artifacts"] = artifacts;
    result["diagnostics"] = diagnostics;
    return result;
}
} // namespace lordly
