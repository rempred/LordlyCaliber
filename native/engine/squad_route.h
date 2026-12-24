#pragma once
#include "engine/scenarios.h"
#include <QMap>

namespace lordly {
// Presentation order only. Native node identities and branch edges are unchanged.
struct SquadRoute {
    int leader = -1;
    QVector<int> rows;
    QVector<int> sharedRows;
    static SquadRoute read(const Scenario &, int squad);
    int number(int nodeId) const { return rows.indexOf(nodeId - 4) + 1; }
    static QVector<int> targets(const QByteArray &, const Eset *context = nullptr);
    static bool extended(const QByteArray &, const Eset *context = nullptr);
    static int action(const QByteArray &); // SquadBehavior (0..12), -1 = preserved
    static bool encodeAction(int action, quint8 &kind, quint8 &move, quint8 &wait);
    static QString actionLabel(int action);
    static QString actionDescription(int action);
    static QString actionName(const QByteArray &);
    static QString builtinNodeName(int id, const Eset *context = nullptr);
    static QString retreatPolicyName(int policy);
    static QString retreatPolicyDescription(int policy);
    static bool isEditableConditionKind(int kind);
    static bool isAreaConditionKind(int kind);
    static bool isSquadConditionKind(int kind);
    static bool isSiteConditionKind(int kind);
    static int stageFlagForSelector(int selector);
    static int selectorForStageFlag(int flag);
    static QString conditionKindName(int kind);
    static QString conditionDescription(int kind);
    static QString conditionName(const Eset &, int id,
                                 const QMap<int, QString> *sites = nullptr,
                                 const QMap<int, QString> *squads = nullptr);
};
} // namespace lordly
