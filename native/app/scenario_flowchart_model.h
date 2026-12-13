#pragma once
#include "engine/event_context.h"
#include "app/event_row_presentation.h"

namespace lordly {
class Project;

// Shared game processing before mission-completion handlers, not VM commands.
ChartEvent missionEndFlow(const Project &);
QVector<ChartEvent> scenarioChart(Project &, const QVector<QPair<QString,EventProgramChoice>> &);
QString storyConditionText(const StoryCondition &);
}
