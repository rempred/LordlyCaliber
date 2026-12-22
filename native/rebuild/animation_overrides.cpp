#include "rebuild/animation_overrides.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/elf_linker.h"
#include <QJsonArray>

namespace lordly {
QByteArray compileBattleCommand(const Compiler &compiler, const QString &directory,
                                bool high, bool overrides) {
    if (!high && !overrides) return acceptedRomBytes(0x21cbc4, 1544);
    TuPatch patch{0x21cbc4U};
    patch.data["lc_command_sizes"] = 0x801e5c70;
    QByteArray config;
    if (high) {
        config += "#define LC_HIGH_ATTACK\n";
        patch.entries["lc_load_high_attack"] = 0x800a4b00;
        patch.entries["lc_reserve"] = 0x80440040;
        patch.data["lc_expanded_stream"] = 0x80450000;
        patch.data["lc_expanded_tail"] = 0x80449000;
    }
    if (overrides) {
        config += "#define LC_OVERRIDES\n";
        patch.entries["lc_load_overrides"] = 0x800a4c00;
        patch.entries["lc_override"] = 0x80460040;
    }
    return compiler.compileTuPatch(config + readBuildFile(":/game/art/battle-command.c"),
                                   directory, "battle_command", patch).bytes;
}

QByteArray rebuildAnimationOverrides(const Rom &rom, const AnimationOverrides &model,
                                     const ClassData &classes, const Compiler &compiler,
                                     const QString &directory, bool shiftedBattle) {
    if (!model.available()) throw Error(model.unavailableReason());
    const auto previous = AnimationOverrideImage::inspect(rom);
    if (!previous.recognized() || previous.rows() != model.image().rows())
        throw Error("Another export owner changed animation overrides");
    const auto definition = AnimationOverrideImage::definition();
    const auto layout = definition["layout"].toObject();
    const bool installed = !model.entries().isEmpty();
    auto result = rom.bytes();
    const auto placement = ClassPlacement::read(rom);
    if (!shiftedBattle) {
        for (const auto &value : definition["sites"].toArray()) {
            const auto site = value.toObject();
            const auto at = site["offset"].toInt();
            QByteArray code;
            if (at == 0x21cbc4) {
                code = compileBattleCommand(compiler, directory, false, installed);
            } else {
                TuPatch patch{quint32(at)};
                if (at == 0x201798) patch.data["lc_related_class"] = 0x80187c59;
                code = installed ? compiler.compileTuPatch(battlePatch(at), directory,
                        "animation_" + QString::number(at, 16), patch).bytes :
                    AnimationOverrideImage::retailOwner(at, site["size"].toInt());
                if (placement && at == 0x201798) code = placement->placedReferences(code, at);
            }
            if (code.size() != site["size"].toInt()) throw Error("Animation owner size mismatch");
            result.replace(at, code.size(), code);
        }
    }
    QByteArray module(layout["moduleSize"].toInt(), char(-1));
    QByteArray bootstrap(layout["bootstrapSize"].toInt(), 0);
    if (installed) {
        const auto authored = model.moduleData(classes);
        module = compiler.compileData(authored, directory, "animation_override_data");
        const auto loader = compiler.compileModule(
            "#define LC_MAGIC 0x4f42534f\n#define LC_VERSION 0x30040\n#define LC_BYTES 2048\n"
            "#define LC_ROM 0x27b0000\n" + readBuildFile(":/game/tools/battle-loader.c"),
            directory, "battle_override_loader", 0x800a4c00, gameHeaders({"common/types.h"}),
            {{"lc_module", 0x80460000}, {"osInvalICache", 0x800900c0}, {"osInvalDCache", 0x80090010}});
        bootstrap = loader.fitOwner(bootstrap.size());
        const auto lookup = compiler.compileModule(readBuildFile(":/game/art/animation-override.c"),
            directory, "battle_override_lookup", 0x80460040,
            gameHeaders({"common/types.h", "game/battle_roster_types.h"}),
            {{"lc_overrides", 0x80460400}, {"lc_override_count", 0x8046000c}});
        module.replace(0x40, 0x3c0, lookup.fitOwner(0x3c0));
    }
    result.replace(layout["bootstrapZ64"].toInt(), bootstrap.size(), bootstrap);
    result.replace(layout["moduleZ64"].toInt(), module.size(), module);
    if (!shiftedBattle) {
        const auto readback = AnimationOverrideImage::inspect(Rom::fromBytes(result));
        if (!readback.recognized() || readback.version() != (installed ? 3 : 0))
            throw Error("Animation override export failed readback: " + readback.reason());
    }
    return result;
}
} // namespace lordly
