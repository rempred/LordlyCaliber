#pragma once
#include "rebuild/tu_patch_compiler.h"
#include <QByteArray>
#include <QMap>
#include <QString>
#include <QtTypes>

namespace lordly {
inline QMap<QString, QByteArray> trainingHeaders() {
    return gameHeaders({"common/types.h", "game/army_records.h", "game/battle_clash.h",
                        "game/boot_archive_record.h", "game/boot_archive_stream.h",
                        "game/boot_memory_copy.h", "game/character_record.h", "game/character_template.h"});
}

inline QMap<QString, quint32> trainingSymbols() {
    return {{"resource_dma_read", 0x8009dbb8}, {"resource_read_header_size", 0x8009daf4},
            {"resource_free", 0x800712c4}, {"boot_resource_archive_load_many", 0x8007acb0},
            {"memcpy_aligned", 0x80080998}, {"clear_bytes", 0x80093380},
            {"character_build_from_class", 0x801d0840}, {"prepare_battle", 0x80172394},
            {"set_mode", 0x8017223c}, {"release_battle", 0x801707f4},
            {"g_training_archive", 0x801d16b0}, {"g_training_selection", 0x80193670},
            {"g_training_override", 0x80197b60}, {"g_training_mode", 0x801936a8},
            {"g_player_character_records", 0x80193bc0}, {"g_scenario_character_records", 0x80195560},
            {"g_squad_records", 0x801971f0}, {"g_scenario_soldier_pool", 0x801953f0},
            {"g_battle_clash_descriptor", 0x801976d8}, {"g_battle_side0_source", 0x801976dc},
            {"g_battle_side1_source", 0x801976e8}};
}
} // namespace lordly
