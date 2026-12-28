#pragma once
#include "rebuild/compiler.h"
namespace lordly {
struct MissionObjectiveTables {
    QByteArray rules;
    QByteArray briefingObjectives;
    bool hasBattlefields = false;
};
MissionObjectiveTables buildMissionObjectiveTables(const Project &project);
quint32 installMissionEntryTitlesData(QByteArray &image, quint32 priorKey = 0);
}
