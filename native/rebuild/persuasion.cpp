#include "rebuild/persuasion.h"
#include "rebuild/tu_patch_compiler.h"
#include <QFile>
namespace lordly {
QByteArray rebuildPersuasion(const Rom &rom, const Persuasion &table, const Compiler &compiler,
                             const QString &directory, PersuasionBuildInfo *info,
                             const Persuasion *priorOverride) {
    const auto prior = priorOverride ? *priorOverride : Persuasion::load(rom);
    if (!prior.unavailable().isEmpty()) throw Error(prior.unavailable());
    if (!table.unavailable().isEmpty()) throw Error(table.unavailable());
    const auto expected = table.storage();
    const bool reuse = prior.installedOffset() && expected.size() <= prior.installedSize();
    const quint32 offset = reuse ? prior.installedOffset() : quint32((rom.bytes().size() + 15) & ~qsizetype(15));
    const auto data = compiler.compileData(expected, directory, "persuasion_table");
    QFile source(":/game/encounters/persuasion-lookup.c");
    if (!source.open(QIODevice::ReadOnly)) throw Error("Missing persuasion lookup C source.");
    TuPatch patch{quint32(Persuasion::ownerOffset)};
    patch.data["lc_persuasion_key"] = Persuasion::ownerAddress + Persuasion::descriptorOffset + 16;
    const auto compiled = compiler.compileTuPatch(source.readAll(), directory, "persuasion_lookup", patch);
    if (compiled.functionExtent > Persuasion::descriptorOffset)
        throw Error("Compiled persuasion lookup overlaps its descriptor");
    const auto code = Persuasion::wrapCompiledOwner(compiled.bytes.first(Persuasion::descriptorOffset),
                                                   offset, expected.size());
    if (data != expected || sha256(code.first(Persuasion::descriptorOffset)) != Persuasion::compiledCodeSha256())
        throw Error("Persuasion compilation differs from the bounded source.");
    auto image = rom.bytes();
    if (prior.installedOffset())
        image.replace(prior.installedOffset(), prior.installedSize(), QByteArray(prior.installedSize(),char(-1)));
    if (prior.installedTable2Offset() && prior.installedTable2Size() &&
        quint64(prior.installedTable2Offset()) + prior.installedTable2Size() <= quint64(image.size()))
        image.replace(prior.installedTable2Offset(), prior.installedTable2Size(),
                      QByteArray(prior.installedTable2Size(), char(-1)));
    if (quint64(offset)+data.size()>quint64(image.size())) image.append(QByteArray(offset+data.size()-image.size(),char(-1)));
    image.replace(offset,data.size(),data);
    while (image.size() % 16) image.append(char(-1));
    image.replace(Persuasion::ownerOffset,code.size(),code);

    quint32 table2Offset = 0, table2Size = 0;
    if (table.table2Modified()) {
        const auto t2Expected = table.table2Resource();
        const auto t2Data = compiler.compileData(t2Expected, directory, "persuasion_table2");
        if (t2Data != t2Expected)
            throw Error("Persuasion Table 2 compilation differs from source.");
        const bool reuseT2 = prior.installedTable2Offset() &&
                             quint32(t2Data.size()) <= prior.installedTable2Size();
        if (reuseT2) {
            table2Offset = prior.installedTable2Offset();
            table2Size = quint32(t2Data.size());
            if (quint64(table2Offset) + table2Size > quint64(image.size()))
                image.append(QByteArray(table2Offset + table2Size - image.size(), char(-1)));
            image.replace(table2Offset, table2Size, t2Data);
        } else {
            while (image.size() < 0x2800000)
                image.append(char(-1));
            while (image.size() % 16)
                image.append(char(-1));
            table2Offset = quint32(image.size());
            table2Size = quint32(t2Data.size());
            image.append(t2Data);
        }
        while (image.size() % 16)
            image.append(char(-1));
    }
    if (info)
        *info = {offset, quint32(data.size()), table2Offset, table2Size};
    if (!table.table2Modified()) {
        const auto reopened=Persuasion::load(Rom::fromBytes(image));
        if (!reopened.unavailable().isEmpty() || reopened.json()!=table.json())
            throw Error("Persuasion export failed readback.");
    }
    return image;
}
}
