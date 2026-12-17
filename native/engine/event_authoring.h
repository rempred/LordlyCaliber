#pragma once
#include "engine/rom.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QVector>
namespace lordly {
struct EventActionType {
    QString type, name, group;
};
struct EventConditionType {
    QString type, name, group;
};
// Compiles structured events into the existing VM. Original code never moves.
class EventAuthoring {
  public:
    static bool supported(int row);
    static bool newMissionSlot(int row);
    static bool isWorldMapRow(int row);
    static bool isCampaignGlobalRow(int row);
    static QJsonArray missionTemplates(int battlefield, int location, int completionFlag,
                                       int openingScene = -1, int victoryScene = -1);
    static QMap<int, QString> triggers();
    static QMap<QString, QString> conditions();
    static QVector<EventConditionType> conditionTypes();
    static QVector<EventConditionType> conditionTypesFor(int group);
    static QMap<QString, QString> actions();
    static bool endsHandler(const QString &type);
    static bool fallsThrough(const QJsonArray &nodes);
    static QVector<EventActionType> actionTypes();
    static QVector<EventActionType> actionTypesFor(int row, int group);
    static QByteArray compile(const QByteArray &, int row, const QJsonArray &trees,
                              const QJsonObject &triggers, const QByteArray *enemies = nullptr);
    static QMap<QString, int> entries(const QByteArray &, int row, const QJsonArray &trees,
                                     const QJsonObject &triggers);
    static bool isSoloRecruit(const QJsonObject &node);
    static QByteArray soloRecruitRecord(const QJsonObject &node);
    static int findSoloRecruitTemplate(const QByteArray &enemies, const QJsonObject &node);
    static bool hasSoloRecruitNodes(const QJsonObject &flagEdits);
    static bool appendSoloRecruitTemplates(const QJsonObject &flagEdits, QByteArray &enemies);
    static void validateSoloRecruitReferences(const QJsonObject &flagEdits, int classCount,
                                              int itemCount);
    static QVector<int> stepPath(const QJsonObject &tree,int relativeOffset);
    // Keys follow the compiler's step paths, including the otherwise arm.
    static QMap<QVector<int>, int> sceneReferences(const QJsonArray &nodes);
    static QMap<QVector<int>, int> sceneRequests(const QJsonObject &tree,
        QMap<QVector<int>, int> *stepOffsets = nullptr);
    static QByteArray compileCondition(const QJsonObject &,int group,int origin,
                                      int yesSelector,int noSelector);
    static void validateReferences(const QJsonArray &, const QSet<int> &scenes, const QSet<int> &flags);
};
}
