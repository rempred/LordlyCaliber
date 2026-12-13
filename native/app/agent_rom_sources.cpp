#include "app/agent_rom_sources.h"
#include "app/agent_disassembly.h"
#include "app/agent_symbol_index.h"
#include "app/agent_targets.h"
#include "engine/archive.h"
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>

namespace lordly {
namespace {
QString hexOffset(qint64 n) {
    return QString("0x%1").arg(n, 8, 16, QChar('0'));
}
QByteArray readFile(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot read " + path + ": " + f.errorString());
    auto bytes = f.readAll();
    if (f.error() != QFile::NoError)
        throw Error("Cannot read " + path + ": " + f.errorString());
    return bytes;
}
void writeFile(const QString &path, const QByteArray &bytes) {
    QFile file(path);
    if (!QDir().mkpath(QFileInfo(path).absolutePath()) ||
        !file.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
        file.write(bytes) != bytes.size() || !file.flush())
        throw Error("Cannot write " + path + ": " + file.errorString());
}
QString tsv(QString value) {
    return value.replace('\\', "\\\\")
        .replace('\t', "\\t")
        .replace('\r', "\\r")
        .replace('\n', "\\n");
}
QByteArray tsvRow(const QStringList &fields) {
    QStringList values;
    for (const auto &field : fields)
        values.append(tsv(field));
    return (values.join('\t') + '\n').toUtf8();
}
QHash<QString, QByteArray> copyAcceptedFiles(const QDir &library, const QDir &out) {
    QHash<QString, QByteArray> hashes;
    QDirIterator files(library.filePath("game/accepted"), QDir::Files | QDir::Hidden,
                       QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const auto info = files.nextFileInfo();
        if (info.isSymLink())
            throw Error("Expected a regular packaged file: " + info.filePath());
        const auto path = library.relativeFilePath(info.absoluteFilePath());
        const auto bytes = readFile(info.absoluteFilePath());
        writeFile(out.filePath(path), bytes);
        hashes.insert(path, sha256(bytes));
    }
    return hashes;
}
void checkDigest(const QHash<QString, QByteArray> &hashes, const QString &path,
                 const QJsonValue &digest) {
    if (!hashes.contains(path) || hashes.value(path) != digest.toString().toLatin1().toLower())
        throw Error("Missing or altered matching C source or header: " + path);
}
} // namespace

QJsonArray regionPlacements(const QJsonObject &region, const QJsonArray &placements) {
    QJsonArray result;
    const auto start = region["offset"].toInteger(), end = start + region["size"].toInteger();
    for (const auto &value : placements) {
        const auto m = value.toObject();
        const auto from = m["start"].toInteger();
        if (start >= from && end <= m["end"].toInteger())
            result.append(QJsonObject{{"name", m["name"]},
                                      {"address", m["address"].toInteger() + start - from}});
    }
    return result;
}

QString regionAssembly(const Rom &rom, const QJsonObject &region, const QJsonArray &placements,
                       bool showOffsets, const AgentSymbolIndex *symbols) {
    const auto start = region["offset"].toInteger(-1), size = region["size"].toInteger(-1);
    if (start < 0 || size <= 0 || (size | start) % 4 || size > rom.bytes().size() ||
        start > rom.bytes().size() - size)
        throw Error("Invalid assembly range: " + region["name"].toString());
    QSet<quint32> addresses;
    QString contextPlacement;
    for (const auto &placement : placements) {
        const auto obj = placement.toObject();
        addresses.insert(quint32(obj["address"].toInteger()));
        if (placements.size() == 1)
            contextPlacement = obj["name"].toString();
    }
    const bool known = addresses.size() == 1;
    const quint32 base = known ? *addresses.cbegin() : 0;
    const bool cpu = region["kind"] == "code" && !region.contains("processor");
    QString source;
    if (cpu) {
        const auto decoded = disassembleGameBlock(rom.bytes(), qsizetype(start), qsizetype(size),
                                                  base, known, symbols, contextPlacement);
        for (qsizetype idx = 0; idx < decoded.size(); ++idx) {
            const auto &ins = decoded[idx];
            source += ".word " + hexOffset(ins.word) + " # " + ins.instruction;
            if (!ins.comment.isEmpty())
                source += " [" + ins.comment + "]";
            if (showOffsets) {
                source += "  | ROM " + hexOffset(ins.offset);
                if (known)
                    source += "  RAM " + hexOffset(ins.address);
            }
            source += '\n';
        }
        return source;
    }
    for (qint64 i = 0; i < size; i += 4) {
        const auto word = u32(rom.bytes(), start + i);
        source += ".word " + hexOffset(word);
        if (showOffsets) {
            source += " # ROM " + hexOffset(start + i);
            if (known)
                source += "  RAM " + hexOffset(base + i);
        }
        source += '\n';
    }
    return source;
}

QJsonArray namedRomAssets(const Rom &rom, const QString &query) {
    QJsonArray result;
    qsizetype at = 0;
    const auto &data = rom.bytes();
    while ((at = data.indexOf("-lh", at)) >= 0) {
        const auto header = at - 2;
        at += 3;
        try {
            const auto member = LhaMember::read(data, header);
            if (member.name.contains(query, Qt::CaseInsensitive))
                result.append(QJsonObject{{"name", member.name},
                                          {"offset", header},
                                          {"headerSize", member.headerSize},
                                          {"storedSize", member.storedSize},
                                          {"decodedSize", member.decodedSize}});
        } catch (const Error &) {
            // A signature inside compressed data can resemble a header.
        }
    }
    return result;
}

namespace {
struct MatchingSources {
    QList<QStringList> producers;
    qsizetype units = 0, includes = 0;
    int partCount = 0, changedParts = 0;
};

MatchingSources writeMatchingIndex(const QDir &out, const Rom &rom, const QJsonObject &owners,
                                   const QHash<QString, QByteArray> &hashes, const QJsonArray &rows,
                                   const QMap<qint64, int> &regionStarts, qint64 indexedBytes) {
    MatchingSources result;
    result.producers.resize(rows.size());
    QByteArray cTable = "c_source\ttargets\tsection\tpart_rom_start\tpart_rom_end_exclusive\tpart_"
                        "ram_start\tretail_bytes_match\tregion\tassembly_file\n";
    const auto imports = QJsonDocument::fromJson(
        readFile(out.filePath("game/accepted/library-imports.json"))).object();
    const auto counts = owners["counts"].toObject();
    if (imports["revision"] != owners["revision"] || imports["fingerprint"] != owners["fingerprint"])
        throw Error("Matching C import and ownership catalogs disagree");

    QSet<QString> sourceFiles, headers;
    QHash<QString, QString> producers;
    for (const auto &entry : imports["imports"].toArray()) {
        const auto producer = entry.toObject();
        const auto path = producer["file"].toString();
        checkDigest(hashes, path, producer["sourceSha256"]);
        sourceFiles.insert(path);
        for (const auto &member : producer["owners"].toArray())
            producers.insert(member.toObject()["symbol"].toString(), path);
        for (const auto &header : producer["dependencies"].toArray()) {
            const auto h = header.toObject();
            checkDigest(hashes, h["file"].toString(), h["sha256"]);
            headers.insert(h["file"].toString());
        }
    }
    if (owners["sources"].toArray().size() != counts["kmcProducers"].toInteger(-1) ||
        imports["imports"].toArray().size() != sourceFiles.size() ||
        sourceFiles.size() != counts["producerSources"].toInteger(-1) ||
        (sourceFiles | headers).size() != counts["sourceAndHeaderFiles"].toInteger(-1) ||
        producers.size() != counts["owners"].toInteger(-1))
        throw Error("Matching C catalog is incomplete");

    auto placements = agent_targets::sources(owners);
    for (const auto &v : owners["excludedRegions"].toArray()) {
        auto part = v.toObject();
        if (part["kind"] != "auxiliary")
            continue;
        part["section"] = "auxiliary";
        placements.append(QJsonObject{{"source", part["source"]}, {"parts", QJsonArray{part}},
                                      {"excludedIndex", -1}});
    }
    for (const auto &entry : placements) {
        const auto owner = entry.toObject();
        const auto path = owner["source"].toString();
        if (!owner.contains("excludedIndex"))
            checkDigest(hashes, path, owner["sourceSha256"]);
        for (const auto &header : owner["headers"].toArray()) {
            const auto h = header.toObject();
            checkDigest(hashes, h["file"].toString(), h["sha256"]);
        }
        for (const auto &name : owner["targets"].toArray())
            if (producers.take(name.toString()) != path)
                throw Error("Inconsistent matching C producer: " + path);
        const auto ranges = owner["targetRanges"].toObject();
        for (const auto &part : owner["parts"].toArray()) {
            const auto p = part.toObject();
            const auto start = p["start"].toInteger(-1), size = p["size"].toInteger(-1);
            if (start < 0 || size <= 0 || start > indexedBytes - size)
                throw Error("Invalid matching C placement for " + path);
            const auto end = start + size;
            QStringList targets;
            if (!p["symbol"].toString().isEmpty()) {
                targets.append(p["symbol"].toString());
            } else {
                // Shared TU data may have no owning function.
                for (auto it = ranges.begin(); it != ranges.end(); ++it)
                    for (const auto &v : it->toArray()) {
                        const auto range = v.toObject();
                        const auto at = range["start"].toInteger();
                        if (at < end && at + range["size"].toInteger() > start) {
                            targets.append(it.key());
                            break;
                        }
                    }
            }
            // The compiler proof can include alignment bytes discarded before ROM placement.
            const auto padding = p["trailingZeroPadding"].toInteger();
            if (padding < 0 || padding > indexedBytes - size)
                throw Error("Invalid matching C proof padding for " + path);
            auto payload = rom.bytes().mid(start, size);
            payload.append(QByteArray(padding, 0));
            const bool matches = sha256(payload) == p["sha256"].toString().toLatin1().toLower();
            ++result.partCount;
            if (!matches)
                ++result.changedParts;
            auto it = regionStarts.upperBound(start);
            for (--it; it != regionStarts.end() && it.key() < end; ++it) {
                const auto row = rows[it.value()].toObject();
                auto &sources = result.producers[it.value()];
                if (!sources.contains(path))
                    sources.append(path);
                cTable += tsvRow({path, targets.join(','), p["section"].toString(),
                                  hexOffset(start), hexOffset(end),
                                  hexOffset(p["address"].toInteger()), matches ? "yes" : "no",
                                  row["name"].toString(), row["assembly"].toString()});
            }
        }
    }
    if (!producers.isEmpty())
        throw Error("Missing matching C target placements");
    writeFile(out.filePath("matching-c.tsv"), cTable);
    result.units = sourceFiles.size();
    result.includes = headers.size();
    return result;
}

int writeAssemblyTree(const QDir &out, const Rom &rom, const QJsonArray &rows,
                      const QJsonArray &placements, const QList<QStringList> &producers,
                      qint64 indexedBytes, const AgentSymbolIndex *symbols) {
    QByteArray regionTable =
        "rom_start\trom_end_exclusive\tsize_bytes\tkind\tname\tprocessor\tambiguous\tassembly_"
        "file\tram_placements\tmatching_c_sources\n";
    QByteArray calleesTable =
        "caller_region\tcaller_placement\trom_offset\tram_address\taccess\ttarget_ram\ttarget_symbol\n";
    int listings = 0;
    static const QRegularExpression assemblyPath(
        R"(\Aasm/original/rev0/(?:[A-Za-z0-9_-]+/)*[A-Za-z0-9_-]+\.s\z)");
    static const QRegularExpression deviceName(
        R"((?:^|/)(?:con|prn|aux|nul|com[0-9]|lpt[0-9])(?:/|\.))",
        QRegularExpression::CaseInsensitiveOption);
    for (int i = 0; i < rows.size(); ++i) {
        const auto row = rows[i].toObject();
        const auto start = row["offset"].toInteger(), size = row["size"].toInteger();
        const auto path = row["assembly"].toString(), name = row["name"].toString();
        const auto mappings = regionPlacements(row, placements);
        QStringList labels;
        for (const auto &m : mappings)
            labels.append(m.toObject()["name"].toString() + "=" +
                          hexOffset(m.toObject()["address"].toInteger()));
        const auto ram = labels.join("; ");
        const auto sources = producers[i].join("; ");
        regionTable += tsvRow({hexOffset(start), hexOffset(start + size), QString::number(size),
                               row["kind"].toString(), name, row["processor"].toString(),
                               row["ambiguous"].toBool() ? "yes" : "no", path, ram, sources});
        if (row["kind"] == "code" && !row.contains("processor") && mappings.size() == 1 &&
            (start | size) % 4 == 0 && start >= 0 && start + size <= rom.bytes().size()) {
            const auto plObj = mappings[0].toObject();
            const QString plName = plObj["name"].toString();
            const quint32 base = quint32(plObj["address"].toInteger());
            const auto decoded = disassembleGameBlock(rom.bytes(), qsizetype(start),
                                                      qsizetype(size), base, true, symbols, plName);
            for (const auto &ins : decoded) {
                if (ins.hasTargetAddress && (ins.access == "call" || ins.access == "jump")) {
                    calleesTable += tsvRow({name, plName, hexOffset(ins.offset),
                                            hexOffset(ins.address), ins.access,
                                            hexOffset(ins.targetAddress), ins.comment});
                } else if (ins.hasEffectiveAddress) {
                    calleesTable += tsvRow({name, plName, hexOffset(ins.offset),
                                            hexOffset(ins.address), ins.access,
                                            hexOffset(ins.effectiveAddress), ins.effectiveSymbol});
                }
            }
        }
        if (path.isEmpty())
            continue;
        if (!assemblyPath.match(path).hasMatch() || deviceName.match(path).hasMatch())
            throw Error("Invalid indexed assembly filename: " + path);
        QString listing = "# " + name + " | normalized ROM [" + hexOffset(start) + ", " +
                          hexOffset(start + size) + ")\n";
        listing += "# RAM placements: " + (ram.isEmpty() ? QString("unknown") : ram) + "\n";
        if (!sources.isEmpty())
            listing += "# Matching C: " + sources + "\n";
        listing += regionAssembly(rom, row, mappings, true, symbols);
        writeFile(out.filePath(path), listing.toUtf8());
        ++listings;
    }
    if (rom.bytes().size() > indexedBytes)
        regionTable += tsvRow({hexOffset(indexedBytes),
                               hexOffset(rom.bytes().size()),
                               QString::number(rom.bytes().size() - indexedBytes),
                               "unmapped_extension",
                               "appended ROM bytes",
                               {},
                               "yes",
                               {},
                               {},
                               {}});
    writeFile(out.filePath("regions.tsv"), regionTable);
    writeFile(out.filePath("callees.tsv"), calleesTable);
    return listings;
}
} // namespace

QJsonObject extractRomSources(const Rom &rom, const QDir &library, const QString &destination) {
    rom.requireSupported();
    if (rom.revision() != 0)
        throw Error("The assembly and matching C map requires US Rev 0");
    const QFileInfo target(destination);
    if (destination.isEmpty() || target.exists() || target.isSymLink())
        throw Error("Choose a new source workspace directory: " + destination);
    const QDir parent = target.absoluteDir();
    const auto accepted = QDir(library.filePath("game/accepted")).canonicalPath();
    if (accepted.isEmpty())
        throw Error("Cannot find game/accepted in the supplied library");
    auto ancestor = parent;
    while (!ancestor.exists()) {
        const auto next = QFileInfo(ancestor.absolutePath()).absoluteDir();
        if (next == ancestor)
            throw Error("Invalid destination directory: " + parent.path());
        ancestor = next;
    }
    const auto parentPath = ancestor.canonicalPath();
    if (parentPath.compare(accepted, Qt::CaseInsensitive) == 0 ||
        parentPath.startsWith(accepted + '/', Qt::CaseInsensitive))
        throw Error("Choose a source workspace outside the packaged game/accepted library");
    if (!parent.mkpath("."))
        throw Error("Cannot create source workspace parent: " + parent.path());
    QTemporaryDir staging(parent.filePath(".lordly-sources-XXXXXX"));
    if (!staging.isValid())
        throw Error("Cannot stage the source workspace: " + staging.errorString());
    const QDir out(staging.path());
    const auto hashes = copyAcceptedFiles(library, out);
    const auto index =
        QJsonDocument::fromJson(readFile(out.filePath("game/accepted/rom-index.json"))).object();
    const auto owners =
        QJsonDocument::fromJson(readFile(out.filePath("game/accepted/rom-owners.json"))).object();
    if (index["profile"] != "us-rev0" || index["revision"].toString().isEmpty() ||
        index["revision"] != owners["revision"] || !index["placements"].isArray() ||
        index["regions"].toArray().isEmpty() || owners["sources"].toArray().isEmpty())
        throw Error("Incomplete or incompatible packaged ROM and matching C indexes");
    const auto rows = index["regions"].toArray(), placements = index["placements"].toArray();
    QMap<qint64, int> regionStarts;
    qint64 indexedBytes = 0;
    for (int i = 0; i < rows.size(); ++i) {
        const auto row = rows[i].toObject();
        const auto size = row["size"].toInteger(-1);
        if (row["offset"].toInteger(-1) != indexedBytes || size <= 0 ||
            size > rom.bytes().size() - indexedBytes)
            throw Error("Invalid physical ROM map at " + hexOffset(indexedBytes));
        regionStarts.insert(indexedBytes, i);
        indexedBytes += size;
    }
    if (indexedBytes != 0x2800000)
        throw Error("US Rev 0 physical map does not cover the retail cartridge");

    const auto symbols = AgentSymbolIndex::load(library);
    const auto matching =
        writeMatchingIndex(out, rom, owners, hashes, rows, regionStarts, indexedBytes);
    const int listings =
        writeAssemblyTree(out, rom, rows, placements, matching.producers, indexedBytes,
                          symbols.get());
    const auto assets = namedRomAssets(rom);
    QByteArray assetTable = "name\trom_header_offset\tstored_bytes\tdecoded_bytes\n";
    for (const auto &v : assets) {
        const auto a = v.toObject();
        assetTable += tsvRow({a["name"].toString(), hexOffset(a["offset"].toInteger()),
                              QString::number(a["storedSize"].toInteger()),
                              QString::number(a["decodedSize"].toInteger())});
    }
    writeFile(out.filePath("assets.tsv"), assetTable);
    QJsonObject result{{"formatVersion", 1},
                       {"generator", "LordlyCaliber-cli --extract-sources"},
                       {"profile", index["profile"]},
                       {"libraryRevision", index["revision"]},
                       {"inputRom", QFileInfo(rom.sourcePath()).fileName()},
                       {"inputOrder", rom.extension()},
                       {"normalizedSha256", QString::fromLatin1(rom.sha256Hex())},
                       {"romBytes", rom.bytes().size()},
                       {"indexedRetailBytes", indexedBytes},
                       {"assemblyFiles", listings},
                       {"indexedRegions", rows.size()},
                       {"acceptedCatalogCounts", owners["counts"]},
                       {"matchingCUnits", matching.units},
                       {"matchingIncludedFiles", matching.includes},
                       {"placedCParts", matching.partCount},
                       {"changedCParts", matching.changedParts},
                       {"namedArchiveMembers", assets.size()}};
    writeFile(out.filePath("source-workspace.json"), QJsonDocument(result).toJson());
    writeFile(
        out.filePath("README.md"),
        "# ROM source workspace\n\n"
        "Search this folder directly. For example, run `rg -i func_0019bd14 matching-c.tsv "
        "regions.tsv` "
        "or `rg -n -F \"jal 0x8016c5bc\" asm`.\n\n"
        "- `asm/original/rev0/` holds exact big-endian words from the supplied ROM. "
        "CPU instructions include decoded comments. Data and RSP code retain raw words. "
        "Each word carries its normalized ROM offset. A unique known RAM address is shown inline; "
        "the header lists every catalogued placement. Branches and jumps use relative or "
        "PC-dependent "
        "annotations when the RAM address is unknown.\n"
        "- `game/accepted/` is the copied portable matching C library, with its headers, companion "
        "files "
        "and manifests. Paths in the indexes are relative to this folder's root.\n"
        "- `matching-c.tsv` joins every placed C section to every overlapping physical region. "
        "`retail_bytes_match` compares the input bytes for the entire section to the accepted "
        "retail digest. "
        "Modified ROMs retain the original C alongside listings of the actual input bytes.\n"
        "- `regions.tsv` covers the cartridge in offset order, including data, archives and "
        "padding. "
        "Any appended bytes beyond the retail map are marked unmapped. "
        "`callees.tsv` indexes every placed direct call/jump and paired `%hi/%lo` global RAM access "
        "across CPU code regions, and `.s` instruction comments include resolved symbol names and "
        "`[0x80xxxxxx]` effective addresses. "
        "`assets.tsv` gives the header locations of recognized LHA members and their sizes. "
        "TSV text fields escape tabs, newlines, carriage returns and backslashes.\n"
        "- `source-workspace.json` identifies the input, normalized digest, catalog revision and "
        "counts.\n\n"
        "All ROM offsets use normalized z64 order and ranges have exclusive ends. "
        "Use the editor's patch operations to install a change; these files are an inspection "
        "snapshot.\n");
    if (!QDir().rename(staging.path(), target.absoluteFilePath()))
        throw Error("Cannot publish the new source workspace: " + target.absoluteFilePath());
    staging.setAutoRemove(false);
    result["directory"] = target.absoluteFilePath();
    return result;
}
} // namespace lordly
