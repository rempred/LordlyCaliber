#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QVector>

namespace lordly {

struct EventTemplateMeta {
    QString id;
    QString name;
    QString category;
    int group = 0;
    QString description;
};

struct EventTemplateParams {
    int battlefield = 1;
    int location = 1;
    int completionFlag = 200;
    int flagId = 200;
    int sceneId = 1078;
    int altSceneId = 1078;
    int targetId = -1;
    QString giftInventory = "consumable";
    int itemId = 1;
    int gothAmount = 5000;
    int recruitTemplate = 0;
    int chaosThreshold = 50;
    bool saveMenu = false;
};

QVector<EventTemplateMeta> standardEventTemplates();

QString uniqueEventRuleId(const QString &base, const QSet<QString> &existingIds);

QJsonObject instantiateEventTemplate(const QString &templateId,
                                     const EventTemplateParams &params,
                                     const QSet<QString> &existingIds = {});

// Remaps battlefield, location, and optional completion flag inside an authored or lifted rule tree
// so it can be cleanly copied into another scenario without stale references.
QJsonObject remapCopiedRule(QJsonObject tree, int dstBattlefield, int dstLocation,
                            int dstCompletionFlag = -1, int srcCompletionFlag = -1,
                            const QSet<QString> &existingIds = {},
                            bool crossScenario = true);

// Scans a list of authored rule trees to find the completion flag set in Lane 5 (Scenario Victory),
// returning -1 if none is found.
int findCompletionFlagInTrees(const QJsonArray &trees);

} // namespace lordly
