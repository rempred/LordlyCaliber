#include "rebuild/persuasion.h"
#include "rebuild/tu_patch_compiler.h"
#include <QFile>
namespace lordly {
QByteArray rebuildPersuasion(const Rom &rom, const Persuasion &table, const Compiler &compiler, const QString &directory) {
    const auto prior = Persuasion::load(rom);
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
    if (quint64(offset)+data.size()>quint64(image.size())) image.append(QByteArray(offset+data.size()-image.size(),char(-1)));
    image.replace(offset,data.size(),data); image.replace(Persuasion::ownerOffset,code.size(),code);
    const auto reopened=Persuasion::load(Rom::fromBytes(image));
    if (!reopened.unavailable().isEmpty() || reopened.json()!=table.json()) throw Error("Persuasion export failed readback.");
    return image;
}
}
