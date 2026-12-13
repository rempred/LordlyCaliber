#include "rebuild/high_attack.h"
#include "engine/custom_runtime.h"
#include "rebuild/accepted_rom.h"
#include "rebuild/animation_overrides.h"
#include "rebuild/elf_linker.h"
#include <QJsonArray>
#include <QJsonDocument>

namespace lordly {
namespace {
constexpr quint32 base = 0x80440000;
constexpr int moduleSize = 0x5000;
QByteArray source(const QString &file) {
    return readBuildFile(":/game/tools/" + file);
}

QByteArray buildModule(const Rom &rom, quint32 capacityBase, const Compiler &compiler,
                       const QString &directory) {
    const auto custom = CustomPlacement::read(rom);
    const auto refs = QJsonDocument::fromJson(source("high-attack-references.json")).array();
    if (refs.size() != 546) throw Error("Incomplete High Attack reference catalog");
    QByteArray data(moduleSize, 0);
    data.replace(0, 4, "OBHS");
    put32(data, 4, 23);
    put32(data, 8, 0x80450000);
    put32(data, 12, 0xffff9810);
    put32(data, 16, refs.size());
    put32(data, 20, 0x940);
    put32(data, 24, 0x801b0000);
    put32(data, 28, 0x80210000);
    if (custom) {
        put32(data, 40, custom->entries.value("lc_round_mode"));
        put32(data, 44, custom->entries.value("lc_menu_iterator"));
    }
    put32(data, 48, capacityBase ? capacityBase + 0x3802 : 0x801971f2);
    put32(data, 52, capacityBase ? capacityBase : 0x80195560);
    int offset = 0x940;
    for (const auto &value : refs) {
        const auto row = value.toArray();
        for (const auto &field : row) {
            bool ok = false;
            const auto word = field.toString().toUInt(&ok, 0);
            if (!ok) throw Error("Invalid High Attack reference");
            put32(data, offset, word);
            offset += 4;
        }
    }
    const auto header = source("high-attack.h");
    auto headers = gameHeaders({"common/types.h", "game/battle_scene.h",
                                "game/battle_roster_record.h", "game/battle_roster_types.h"});
    headers["high-attack.h"] = header;
    const QMap<QString, quint32> state{
        {"lc_expanded_owner", 0x8044a820}, {"lc_owner_tail", 0x80443820},
        {"lc_expanded_stream", 0x80450000}, {"lc_expanded_tail", 0x80449000},
        {"lc_terminal_state", 0x800c4c26}, {"lc_high_water", base + 36},
        {"lc_round_mode", base + 40}, {"lc_menu_iterator", base + 44},
        {"lc_sources", base + 48}, {"lc_enemies", base + 52}, {"lc_scanning", base + 56}};
    auto symbols = state;
    symbols.insert({{"g_battle_scene_context", 0x801ce8bc}, {"g_battle_command_stream", 0x801ce8c0},
                    {"lc_command_sizes", 0x801e5c70}, {"lc_installed", base + 32},
                    {"lc_references", base + 0x940}, {"lc_reference_count", base + 16},
                    {"lc_iterator_active", 0x801d9744}});
    auto part = [&](const QString &name, int at, int size, const QString &entry) {
        const auto code = compiler.compileModule(source("high-attack-" + name + ".c"), directory,
                                                 "battle_" + name, base + at, headers, symbols);
        if (code.entries.value(entry) != base + at) throw Error("Wrong battle entry " + entry);
        data.replace(at, size, code.fitOwner(size));
    };
    part("layout", 0x40, 0x3c0, "lc_reserve");
    part("stream", 0x400, 0x200, "lc_next");
    auto member = [&](quint32 start, quint32 at, quint32 size, const QString &name) {
        TuPatch patch{start};
        patch.expansion = TuPatch::Allocation{base + at, size};
        patch.relocate = [](quint32 address) { return address; };
        patch.headers["high-attack.h"] = header;
        patch.data = state;
        patch.entries["lc_next"] = base + 0x400;
        const auto code = compiler.compileTuPatch(battlePatch(start), directory, "battle_" + name, patch);
        data.replace(at, size, code.fitOwner(size));
    };
    member(0x1f3540, 0x600, 0x340, "cleanup");
    member(0x2159d0, 0x1b00, 0x500, "interrupt");
    member(0x21ebbc, 0x2000, 0x3000, "playback");
    return data;
}
} // namespace

void rebuildHighAttack(const Project &project, const Compiler &compiler, const QString &directory,
                       BuildResult &result, quint32 capacityBase, bool remove) {
    if (!project.tools()) return;
    const auto &setting = project.tools()->highAttack();
    if (remove ? !setting.loadedEnabled() : !setting.enabled()) return;
    const auto rom = Rom::fromBytes(result.image);
    const auto before = HighAttack::load(rom);
    if (!before.available() || before.enabled() != remove)
        throw Error("Cannot compose High Attack: " + before.unavailableReason());
    const bool overrides = rom.bytes().mid(0x27b0000, 4) == "OBSO";
    const auto attacks = AttackPlacement::read(rom);
    for (const auto &value : HighAttack::definition()["sites"].toArray()) {
        const auto site = value.toObject();
        const auto name = site["name"].toString();
        const int at = site["rom"].toInt(), size = site["size"].toInt();
        const auto address = quint32(site["ram"].toInteger());
        QByteArray bytes;
        if (name == "insert") {
            bytes = compileBattleCommand(compiler, directory, !remove, overrides);
        } else if (name == "module") {
            bytes = remove ? QByteArray(size, char(-1)) : buildModule(rom, capacityBase, compiler, directory);
        } else if (name == "loader" || name == "continuation") {
            const QByteArray config = name == "loader" ?
                "#define LC_HIGH_ATTACK\n#define LC_MAGIC 0x4f424853\n#define LC_VERSION 23\n" :
                "#define LC_CONTINUATION\n#define LC_BYTES 0x5000\n#define LC_ROM 0x27a0000\n";
            QMap<QString, quint32> imports{{"lc_module", base}, {"osInvalICache", 0x800900c0},
                                          {"osInvalDCache", 0x80090010}};
            if (name == "loader") imports["lc_battle_dma"] = 0x800a020c;
            bytes = remove ? QByteArray(size, 0) :
                compiler.compileModule(config + source("battle-loader.c"), directory, "battle_" + name,
                    address, gameHeaders({"common/types.h"}), imports).fitOwner(size);
        } else {
            // Custom attack playback already includes the split-stream handlers.
            // Keep its authenticated round-mode caller available for that owner.
            if (name == "playback" && attacks) continue;
            const bool shared = name == "interrupt" || name == "playback";
            const int extent = shared ? HighAttack::entrySize : size;
            if (remove) {
                bytes = acceptedRomBytes(at, extent);
            } else {
                const bool iterator = name == "iterator";
                const auto offset = name == "cleanup" ? 0x600 : name == "interrupt" ? 0x1b00 : 0x2000;
                const auto symbol = name == "cleanup" ? "battle_scene_teardown" :
                                    name == "interrupt" ? "func_002159D0" : "func_0021EBBC";
                const QByteArray config = iterator ? QByteArray("#define LC_ITERATOR\n") :
                    QByteArray("#define LC_OWNER ") + symbol + "\n";
                TuPatch patch{quint32(at)};
                patch.entries = {{"lc_load_high_attack", 0x800a4b00}, {"lc_next", base + 0x400},
                                 {"lc_run", base + offset}};
                const auto code = compiler.compileTuPatch(config + source("high-attack-entry.c"),
                                                         directory, "battle_entry_" + name, patch);
                bytes = code.fitOwner(extent);
            }
        }
        result.image.replace(at, bytes.size(), bytes);
    }
    const auto after = HighAttack::load(Rom::fromBytes(result.image));
    if (!after.available() || after.enabled() == remove)
        throw Error("High Attack C readback failed: " + after.unavailableReason());
    if (!remove)
        result.report << "Compiled experimental High Attack stream split. Requires Expansion Pak and Project64 Interpreter.";
    else if (!setting.enabled()) result.report << "Restored retail battle stream owners";
}
} // namespace lordly
