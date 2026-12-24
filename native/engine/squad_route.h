#pragma once
#include "engine/scenarios.h"
#include <QMap>
#include <QPointF>
#include <optional>

namespace lordly {
struct LegionInfo {
    int groupId = 0;
    int pattern = 0;
    int leaderRow = -1;
    QVector<int> memberRows;
};

struct LegionLayout {
    static constexpr int maxLegions = 9;
    static constexpr int maxMembers = 5;
    static constexpr int patternCount = 9;

    static int groupAt(const Eset &e, int row);
    static int patternAt(const Eset &e, int row);
    static void setGroupAt(Eset &e, int row, int group, int pattern);
    static QVector<LegionInfo> legions(const Eset &e);
    static std::optional<LegionInfo> legionForSquad(const Eset &e, int row);
    static int leaderRow(const Eset &e, int row);
    static bool isFollower(const Eset &e, int row);
    static int slotIndex(const Eset &e, int row);
    static int nextAvailableGroupId(const Eset &e);
    static QString patternName(int pattern);
    static QString patternShortName(int pattern);
    static QPointF localOffset(int pattern, int slot); // (Forward, Left) from D_801EACE0
    static int chainParentSlot(int pattern, int slot);
    static QPointF worldOffset(int pattern, int slot, int leaderFacingCode);
    static double terrainSlowdown(int memberCount);
};

// Presentation order only. Native node identities and branch edges are unchanged.
struct SquadRoute {
    int leader = -1;
    QVector<int> rows;
    QVector<int> sharedRows;
    static SquadRoute read(const Scenario &, int squad, bool followLeader = true);
    int number(int nodeId) const { return rows.indexOf(nodeId - 4) + 1; }
    static QVector<int> targets(const QByteArray &, const Eset *context = nullptr);
    static bool extended(const QByteArray &, const Eset *context = nullptr);
    static bool isKind14Node(const QByteArray &, const Eset *context);
    static bool isKind20Node(const QByteArray &, const Eset *context);
    static int conditionChainCount(const QByteArray &, const Eset *context = nullptr);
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
