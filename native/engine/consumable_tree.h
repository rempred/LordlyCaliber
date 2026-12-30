#pragma once
#include "engine/rom.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QVector>

namespace lordly {
class ConsumableEffects;

struct ConsumableEffectMeta {
    QString type;
    QString name;
    QString category;
    QString help;
    bool supportsPercent = false;
    bool hasRange = true;
    bool isChoice = false;
    bool isNone = false;
};

struct ConsumableConditionMeta {
    QString type;
    QString name;
    QString category;
    QString help;
    bool hasValue = false;
    bool isChoice = false;
    int minVal = 0;
    int maxVal = 100;
};

struct ConsumableTemplateMeta {
    QString id;
    QString name;
    QString category;
    QString description;
    QJsonArray steps;
};

struct ConsumablePreviewTarget {
    QString name;
    bool soldier = false;
    int hp = 150;
    int maxHp = 200;
    int limitHp = 200;
    int fatigue = 25;
    bool petrified = false;
    int level = 15;
    int classId = 1;
    int element = 2;
    bool female = false;
    bool leader = false;
    bool undead = false;
    int alignment = 50;
    int luck = 50;
    int chaosFrame = 50;
    bool isNight = false;
};

struct ConsumablePreviewOutcome {
    bool usable = false;
    QString summary;
};

class ConsumableTree {
  public:
    static QString targetSummary(int mode, int flags);
    static bool supported(int item);
    static QJsonArray retail(int item, const ConsumableEffects &effects);
    static QMap<QString, QString> actions();
    static QMap<QString, QString> conditions();
    static QVector<ConsumableEffectMeta> effectCatalog();
    static QVector<ConsumableConditionMeta> conditionCatalog();
    static QVector<ConsumableTemplateMeta> templates();
    static QStringList elementNames();
    static QStringList genderNames();
    static QString label(const QJsonObject &node);
    static QString retailUse(int item);
    static QJsonObject action(const QString &type);
    static QPair<int, int> amountRange(const QString &type, bool percent);
    static QJsonObject condition(const QString &type);
    static bool usesCustomStoryFlags(const QJsonArray &tree);
    static QVector<int> referencedStoryFlags(const QJsonArray &tree);
    static ConsumablePreviewOutcome simulate(const QJsonArray &tree, bool mapContext,
                                             const ConsumablePreviewTarget &target);
    static void validate(const QJsonArray &tree);
    // Fixed-width nodes, forward branches only. Runtime never follows editor text.
    static QByteArray compile(const QJsonArray &tree);
};
} // namespace lordly
