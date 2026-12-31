#pragma once
#include "engine/save_runtime.h"
#include "rebuild/compiler.h"
namespace lordly {
struct SaveRuntimeBuild {
    CompiledModule code;
    CompiledModule compression;
    CompiledModule capacityMigration;
    SavePlacement placement;
    QMap<quint32, QByteArray> pakFragments;
    bool expandedArmies = false;
};
SaveRuntimeBuild buildSaveRuntime(quint32 discovery, const Compiler &compiler,
                                  const QString &directory, quint32 compressionAddress,
                                  bool expandedArmies = false, quint32 customFlagsRam = 0,
                                  quint32 itemInventoryRam = 0, int bagCapacity = 40,
                                  quint32 squadRecordsRam = 0x801971f0U,
                                  quint32 nativeServicesRam = 0,
                                  quint32 equipmentInventoryRam = 0,
                                  int equipmentInventoryCapacity = 278);
SavePlacement installSaveRuntime(QByteArray &rom, const SaveRuntimeBuild &build,
                                 const SavePlacement &prior);
} // namespace lordly
