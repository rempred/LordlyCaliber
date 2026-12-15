#pragma once
#include "engine/event_flow.h"
#include <QJsonObject>
#include <QString>
#include <QVector>

namespace lordly {
class Project;

struct AuthoredStepInfo {
    enum Kind { None, DecisionIf, ConditionLeaf, BranchFolder, Action };
    Kind kind = None;
    QJsonObject node;
    QString branchContext; // "THEN", "ELSE", "Answer", or ""
    QString boxTitle;      // "IF Condition", "THEN Action", "ELSE Action", "THEN Branch", etc.
    QString changeLabel;   // "Change IF…", "Change THEN…", "Change ELSE…", "Change Action…"
    QString description;   // Plain-English explanation (never empty)
    QVector<int> editPath;
    QVector<int> ifPath;
    QVector<int> branchPath;
    int childCount = 0;
    int flagId = -1;
};

// Plain-English explanation for any retail step (never returns empty text).
QString describeRetailStep(const StoryAction &action, const StoryCondition &predicate,
                           bool isDecision, bool isRequirement, bool isReference,
                           const QString &referenceDestination);

// Resolves a tree path in an authored JSON event rule into rich step metadata.
AuthoredStepInfo describeAuthoredStep(const QJsonObject &tree, const QVector<int> &path,
                                      const QString &displayLabel, int row, Project *project);

} // namespace lordly
