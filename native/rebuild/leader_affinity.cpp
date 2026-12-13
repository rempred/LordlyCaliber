#include "rebuild/leader_affinity.h"
#include "engine/leader_affinity.h"
#include "engine/rom.h"
#include "rebuild/compiler.h"
#include "rebuild/elf_linker.h"
#include "rebuild/tu_patch_compiler.h"
#include <QByteArray>
#include <QString>
#include <QtTypes>

namespace lordly {
LeaderAffinityBuild buildLeaderAffinity(const LeaderAffinity &model, quint32 address,
    quint32 romOffset, const Compiler &compiler, const QString &directory) {
    TuPatch patch{quint32(LeaderAffinity::offset)};
    patch.entries = {{"battle_side_zero_leader", 0x801c9380},
                     {"battle_side_one_leader", 0x801c92f8}};
    patch.data["lc_affinity_directory"] = LeaderAffinity::address + LeaderAffinity::directoryOffset;
    auto module = compiler.compileTuPatch(readBuildFile(":/game/tools/leader-affinity.c"),
                                          directory, "leader_affinity", patch);
    LeaderAffinityBuild result{model.runtimeData(), module.bytes};
    const int at = LeaderAffinity::directoryOffset;
    if (module.functionExtent > at || sha256(result.owner.first(at)) != LeaderAffinity::codeHash)
        throw Error("Unexpected compiled combat-affinity owner");
    result.owner.replace(at, 8, "LCAF0003");
    put32(result.owner, at + 8, romOffset);
    put32(result.owner, at + 12, address);
    put32(result.owner, at + 16, quint32(result.data.size()));
    result.owner.replace(at + 24, 32, QByteArray::fromHex(sha256(result.data)));
    return result;
}
} // namespace lordly
