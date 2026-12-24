#pragma once
#include "engine/event_script.h"
#include "engine/scene_events.h"
#include <array>
namespace lordly {
class CampaignMap;
class Dialogues;
struct StoryField {
    QString label, key;
    int offset = -1, value = 0, minimum = 0, maximum = 255;
    QMap<int, QString> choices;
    QString kind;
    enum Mode { Operand, FlagValue, WorldRule, SquadState, BooleanComparison, VisitorCheck } mode = Operand;
    int mask = 65535;
    int location = -1, rule = -1, condition = -1, shift = 0;
};
struct StoryCondition {
    // test = atomic predicate; all/any/not = proven boolean composition.
    // Predicate editors belong here, not also in StoryAction::fields.
    QString operation, title;
    QVector<StoryCondition> children;
    QVector<StoryField> fields;
};
struct StoryWorldChain {
    int anchorOffset = -1;
    QVector<int> offsets;
    QString title;
    QVector<int> fieldIndices;
    QVector<int> locationIds;
    bool skipped = false;
};
struct StoryAction {
    QString kind, title, detail;
    QVector<int> instructions;
    QVector<StoryField> fields;
    int target = -1, otherwise = -1, scene = -1;
    bool advanced = false;
    StoryCondition condition;
    int answerScene = -1;
    int requestOffset = -1; // Event opcode that launches scene, including in a folded visit.
    bool skippable = false;
    int skipAnchor = -1;
    QVector<int> skipOffsets;
    bool skipped = false;
    QVector<StoryWorldChain> worldChains;
};
struct PlayerAnswer {
    int value = -1, destination = -1;
    QString text;
    QStringList effects;
};
struct PlayerDecision {
    bool keptOutcome = false;
    bool addedCondition = false;
    int entry = -1, group = -1, archive = -1, dialogue = -1, selector = -1, questionOffset = -1;
    QString scene;
    QStringList commonEffects;
    StoryField answerField;
    std::array<PlayerAnswer,2> answers;
};
struct SceneGift {
    std::optional<quint16> shown;
    QStringList flags;
    QVector<int> grants;
};
struct SceneAnswerReaction {
    std::optional<SceneGift> gift;
    int selector = -1, requestOffset = -1;
    DirectorLaunchTranslations translations;
    QStringList effects;
    QMap<int, bool> flags;
};
struct SceneAnswerDecision {
    int selector = -1;
    SceneAnswerReaction first, second;
    QSet<int> missingFlags;
    const SceneAnswerReaction &reaction(int answer) const { return answer == 1 ? first : second; }
};
struct StoryEvent {
    int entry = 0, group = -1;
    QString title, trigger;
    QVector<StoryField> triggerFields;
    QVector<int> triggerInstructions;
    QVector<StoryAction> requirements;
    QVector<StoryAction> actions;
    bool simpleVisit = false;
    bool disabled = false;
    QString authoredId;
    int ruleIndex = -1; // Zero-based position within this trigger's native table.
};
struct EventNameContext {
    QMap<int, QString> templates;
    QMap<int, QString> consumables;
    QMap<int, QString> equipment;
    QMap<int, QString> characters;
    QByteArray enemyData;
};
class EventFlow {
  public:
    // Projection of current instructions, never a second saved event model.
    static QVector<StoryEvent> read(const Rom &, const SceneEvents &, const ScenePrograms &, int row,
                                    bool originalSceneText = true,bool structural=true,const CampaignMap *locations=nullptr,
                                    const Dialogues *dialogues=nullptr,const EventNameContext *customNames=nullptr);
    static void set(SceneEvents &, const ScenePrograms &, int row, const StoryField &, int value);
    static QVector<PlayerDecision> playerDecisions(const QVector<StoryEvent> &, const QByteArray &program,
        const ScenePrograms &, const Dialogues &, const QJsonObject &gates, int row);
    static std::optional<SceneAnswerDecision> sceneDecision(const QVector<StoryEvent> &, const QByteArray &program,
        const SceneEventSite &, int selector, const QJsonObject &gates, const QMap<int,bool> &sampleFlags = {});
    // The order here is the order shown in the dialogue, independent of the byte values.
    static QVector<QPair<int,QString>> questionAnswers(int selector,const ScenePrograms &,const Dialogues &);
    static QVector<int> questionSelectors(const ScenePrograms &);
};
}
