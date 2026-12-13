#pragma once
#include "engine/event_flow.h"
#include <functional>

class QWidget;
namespace lordly {
class Project;
class EventRuleEditService;
void showPlayerDecisions(QWidget *, Project *, EventRuleEditService &, int row, int entry,
                         QVector<PlayerDecision>, QVector<StoryEvent>,
                         std::function<void(int, int, int)> editCutscene,
                         std::function<void(QJsonObject)> createRule);
} // namespace lordly
