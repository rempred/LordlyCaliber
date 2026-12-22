#include "rebuild/display_tools.h"
#include "engine/display_tool.h"
#include "engine/rom.h"
#include "engine/tool_artwork.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/elf_linker.h"
#include "rebuild/tu_patch_compiler.h"
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <utility>

namespace lordly {
QByteArray compileDisplaySite(const Compiler &compiler, const QString &directory, const QString &name,
                              const QJsonObject &site, const QJsonObject &module,
                              const QByteArray &artwork, bool enabled,
                              const QMap<QString, quint32> &symbolOverrides) {
    const auto address = quint32(site["ram"].toInteger());
    const int size = site["size"].toInt();
    const auto unit = "display_" + name;
    const auto kind = site["name"].toString();
    const bool caller = kind == "native-hook";
    if (!enabled) {
        if (caller) return acceptedRomBytes(site["rom"].toInt(), size);
        return QByteArray(size, kind == "source-module" ? char(-1) : 0);
    }
    QMap<QString, quint32> symbols;
    const auto imports = site["symbols"].toObject();
    for (auto i = imports.begin(); i != imports.end(); ++i)
        symbols.insert(i.key(), quint32(i->toInteger()));
    for (auto i = symbolOverrides.cbegin(); i != symbolOverrides.cend(); ++i)
        symbols.insert(i.key(), i.value());
    if (caller) {
        const auto patches = QJsonDocument::fromJson(readBuildFile(":/generated/display-patches.json")).object();
        TuPatch patch{quint32(site["rom"].toInt())};
        patch.entries = symbols;
        patch.relocate = [](quint32 value) { return value; };
        patch.headers = gameHeaders({"game/ovl09_legion_slot.h"});
        patch.headers["ovl09_legion_slot.h"] = patch.headers.take("game/ovl09_legion_slot.h");
        return compiler.compileTuPatch(patches[name].toString().toUtf8(), directory, unit + "_caller", patch).bytes;
    }
    auto headers = gameHeaders({"common/types.h", "game/selection_display_rows.h", "game/character_record.h",
                                "game/army_records.h", "game/combat_draw_commands.h"});
    const auto length = module["payloadBytes"].toInt();
    auto config = QString("#define LC_%1 1\n#define LC_SIGNATURE %2U\n#define LC_VERSION %3\n"
                          "#define LC_ROM %4\n#define LC_BYTES %5\n")
                      .arg(name.toUpper()).arg(module["signature"].toInteger()).arg(module["version"].toInt())
                      .arg(module["rom"].toInt()).arg(length).toLatin1();
    const auto source = readBuildFile(":/game/tools/" + site["source"].toString());
    if (kind != "source-module") {
        const bool continuation = kind.endsWith("continuation");
        if (continuation) config += "#define LC_CONTINUATION 1\n";
        return compiler.compileModule(config + source, directory, unit + (continuation ? "_dma" : "_loader"),
                                      address, headers, symbols).fitOwner(size);
    }
    if (artwork.size() != (name == "chaos" ? 384 : 512))
        throw Error("Unexpected display texture extent");
    QByteArray pixels = "#define LC_TEXTURE {";
    for (char byte : artwork) pixels += QByteArray::number(quint8(byte)) + ',';
    headers["artwork.h"] = pixels + "}\n";
    auto bytes = compiler.compile(config + readBuildFile(":/game/tools/" + site["artwork"].toString()),
                                  directory, unit + "_art", address, ".data", headers);
    if (bytes.size() != length || length > size || u32(bytes, 0) != quint32(module["signature"].toInteger()) ||
        u32(bytes, 4) != quint32(module["version"].toInt()))
        throw Error("Unexpected display module layout");
    const auto code = compiler.compileModule(config + source, directory, unit + "_draw", address + 0x100,
                                             headers, symbols);
    if (code.entries.value("lc_" + name + "_draw") != address + 0x100)
        throw Error("Display draw function moved outside its entry");
    const auto capacity = site["codeBytes"].toInt();
    bytes.replace(0x100, capacity, code.fitOwner(capacity));
    bytes.append(QByteArray(size - length, char(-1)));
    return bytes;
}

void rebuildDisplayTools(const Project &project, const Compiler &compiler, const QString &directory,
                         BuildResult &result, bool skipLuck, bool skipAlignment) {
    if (!project.tools()) return;
    for (auto kind : {ToolLabel::Luck, ToolLabel::Alignment}) {
        if ((kind == ToolLabel::Luck && skipLuck) || (kind == ToolLabel::Alignment && skipAlignment))
            continue;
        const auto &setting = project.tools()->displayTool(kind);
        if (!setting.enabled() && !setting.modified()) continue;
        const auto original = DisplayTool::load(project.rom(), kind);
        if (!original.available()) throw Error(original.unavailableReason());
        const auto definition = DisplayTool::definition(kind);
        const auto name = definition["name"].toString();
        const auto sites = definition["sites"].toArray();
        const auto module = sites.last().toObject();
        QByteArray texture;
        if (setting.enabled())
            texture = original.enabled() ? project.rom().bytes().mid(module["rom"].toInt() + 0x520, 512)
                                         : displayToolTexture(Rom::fromBytes(result.image), kind);
        for (const auto &value : sites) {
            const auto site = value.toObject();
            const int at = site["rom"].toInt(), size = site["size"].toInt();
            if (result.image.mid(at, size) != project.rom().bytes().mid(at, size))
                throw Error("Another rebuild owner overlaps the " + name + " display");
            const auto bytes = compileDisplaySite(compiler, directory, name, site, module, texture, setting.enabled());
            DisplayTool::validateCompiled(site, bytes, setting.enabled());
            result.image.replace(at, size, bytes);
        }
        const auto rebuilt = DisplayTool::load(Rom::fromBytes(result.image), kind);
        if (!rebuilt.available() || rebuilt.enabled() != setting.enabled())
            throw Error("Rebuilt " + name + " display failed readback");
        result.report << (setting.enabled() ? "Compiled " + name + " display and current-ROM artwork (Expansion Pak)"
                                           : "Restored native " + name + " display");
    }
}

void rebuildDisplayToolPayloadPostShift(const Project &project, ToolLabel kind, const LinkedLayout &layout,
                                        const Compiler &compiler, const QString &directory, BuildResult &result) {
    const auto definition = DisplayTool::definition(kind);
    const auto name = definition["name"].toString();
    const auto sites = definition["sites"].toArray();
    const auto module = sites.last().toObject();
    const auto original = DisplayTool::load(project.rom(), kind);
    const QByteArray texture =
        original.enabled() && project.rom().bytes().mid(module["rom"].toInt(), 4) != QByteArray(4, char(-1))
            ? project.rom().bytes().mid(module["rom"].toInt() + 0x520, 512)
            : displayToolTexture(Rom::fromBytes(result.image), kind);
    QMap<QString, quint32> overrides;
    if (kind == ToolLabel::Alignment) {
        // Resolve local static D_80213778 in ovl_09 by (scope, retailVram), falling back to retail 0x80213778.
        quint32 resolved = 0x80213778U;
        for (const auto &sym : layout.symbols) {
            if (sym.scope == "ovl_09" && sym.retailVram == 0x80213778U) {
                resolved = sym.vram;
                break;
            }
        }
        overrides.insert("D_80213778", resolved);
    }
    for (const auto &value : sites) {
        const auto site = value.toObject();
        if (site["name"].toString() == "native-hook")
            continue;
        const int at = site["rom"].toInt(), size = site["size"].toInt();
        const auto bytes = compileDisplaySite(compiler, directory, name, site, module, texture, true, overrides);
        if (bytes.size() != size)
            throw Error("Post-shift display module size mismatch for " + name);
        result.image.replace(at, size, bytes);
    }
    result.report << "Compiled post-shift " + name + " display Expansion Pak payload";
}
} // namespace lordly
