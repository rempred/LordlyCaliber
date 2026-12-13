#pragma once
#include "app/agent_common.h"
#include "engine/project.h"
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

namespace lordly {
bool tryStructuredCombatOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited);
bool tryStructuredWorldOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited);
bool tryStructuredStoryOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited,
                          AgentStagedWrites &files);
bool tryStructuredArtworkOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited,
                            AgentStagedWrites &files);

} // namespace lordly
