#pragma once
#include "engine/class_data.h"
#include "engine/rom.h"
#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QVector>
#include <array>

namespace lordly {
class Dialogues;
class ScenePrograms;

struct OathOption {
    QString text;
    QVector<quint8> scores; // indexed directly by archetype 0..archetypeCount()-1
    quint8 legacyUnusedScore = 0;
    bool operator==(const OathOption &o) const = default;
};

struct OathQuestion {
    QString promptText; // Plain text Odiron asks (newlines encode as @n)
    QString replyText;  // Plain text Magnus speaks using @%7 for the chosen word
    QVector<OathOption> options;
    bool operator==(const OathQuestion &o) const = default;
};

struct StartingSquadSlot {
    QString customTemplateId;
    int retailTemplateId = -1;
    QByteArray editedRecord;
    bool operator==(const StartingSquadSlot &o) const = default;
};

struct OathArchetype {
    QString name;
    std::array<QVector<quint16>, 4> rankGifts{}; // [0=1st, 1=2nd, 2=3rd, 3=4th (optional)]
    QVector<quint16> bonusGifts;                 // awarded when this archetype finishes 1st
    std::array<qint8, 8> statOffsets{};          // HP, STR, VIT, INT, MEN, AGI, DEX, LUCK
    std::array<StartingSquadSlot, 4> oathSlots{}; // Squad 1..4 (1st..4th Place)
    bool operator==(const OathArchetype &o) const = default;
};

enum class StartingJoinPoint {
    Graduation = 0,
    TennePlains = 1,
};

struct ExtraStartingSquad {
    QString id;
    QString name;
    StartingJoinPoint joinPoint = StartingJoinPoint::Graduation;
    int conditionArchetype = -1; // -1 = Always; 0..N-1 = when that archetype finishes conditionRank
    int conditionRank = 0;       // 0=1st, 1=2nd, 2=3rd, 3=4th
    bool applyStatBonus = true;
    StartingSquadSlot slot;
    bool operator==(const ExtraStartingSquad &o) const = default;
};

struct CustomRecruitmentTemplate {
    QString id;
    QString name;
    QByteArray record;
    bool operator==(const CustomRecruitmentTemplate &o) const = default;
};

struct ResolvedExtraStartingSquad {
    int templateId = 0;
    StartingJoinPoint joinPoint = StartingJoinPoint::Graduation;
    int conditionArchetype = -1;
    int conditionRank = 0;
    bool applyStatBonus = true;
};

struct ResolvedGraduationTemplates {
    int magnusTemplateId = 400;
    QVector<std::array<int, 4>> oathTemplateIds; // [arch 0..N-1][slot 0..3]
    QVector<ResolvedExtraStartingSquad> extraStartingSquads;
    QMap<QString, int> customTemplateIds; // custom id -> 0-based enemyData index
    bool usesIndependent = false;
    bool remapsStoryInterpreter = false;
};

class GraduationOath {
  public:
    static constexpr int retailQuestionCount = 6;
    static constexpr int minQuestions = 1;
    static constexpr int maxQuestions = 12;
    static constexpr int retailOptionsPerQuestion = 6;
    static constexpr int minChoicesPerQuestion = 2;
    static constexpr int maxChoicesPerQuestion = 8;
    static constexpr int retailOptionCount = retailQuestionCount * retailOptionsPerQuestion; // 36
    static constexpr int retailArchetypeCount = 4;
    static constexpr int minArchetypes = 4;
    static constexpr int maxArchetypes = 16;
    static constexpr int retailRankTierCount = 3;
    static constexpr int rankTierCount = 4; // 1st, 2nd, 3rd, and optional 4th
    static constexpr int retailGiftSlotsPerTier = 4;
    static constexpr int retailBonusSlotsPerArchetype = 2;
    static constexpr int maxGiftsPerList = 16;
    static constexpr int maxTotalAwardedGifts = 64;
    static constexpr int statCount = 8;
    static constexpr int oathSquadSlots = 4;
    static constexpr int retailMagnusTemplate = 400;
    static constexpr int retailOathBaseTemplate = 430;
    static constexpr quint16 emptyGift = 0xFFFF;
    static constexpr int ceremonySceneSelector = 542;
    static constexpr int ceremonyDialogueArchive = 1;
    static constexpr int reservedArchetypeRankFlagStart = 736; // lc_custom_story_flags[60..63]

    static constexpr quint32 optionsRomOffset = 0x2A82D0;
    static constexpr quint32 rankGiftsRomOffset = 0x2A88B4;
    static constexpr quint32 bonusGiftsRomOffset = 0x2A8914;
    static constexpr quint32 statOffsetsRomOffset = 0x24BAF8;

    static GraduationOath load(const Rom &rom);
    static QString defaultQuestionPrompt(int questionIndex);
    static QString defaultQuestionReply(int questionIndex);
    static QString defaultArchetypeName(int arch);
    static QString statName(int stat);
    static QString oathSlotName(int slot);
    static QString rankOrdinal(int rank);
    static int retailOathTemplateId(int slot, int arch) {
        return retailOathBaseTemplate + arch * 4 + slot;
    }
    static QByteArray makeStarterRecord(int classId = 5);

    // Syncs Dialogue Archive 1 and Cutscene 542 whenever questions were added/removed
    // or any question prompt/reply text changed from retail.
    static void syncSceneAndDialogue(const GraduationOath &oath, Dialogues &dialogues,
                                     ScenePrograms &scenes);

    bool available() const { return available_; }

    // ---- Questions & Choices ----
    int questionCount() const { return int(questions_.size()); }
    const QVector<OathQuestion> &questions() const { return questions_; }
    const OathQuestion &question(int q) const { return questions_.at(q); }
    QString questionSummary(int q) const;
    void setQuestionPrompt(int q, const QString &prompt);
    void setQuestionReply(int q, const QString &reply);
    void setChoice(int q, int c, const OathOption &option);
    int addQuestion(const QString &prompt, const QString &reply);
    void removeQuestion(int q);
    int addChoice(int q, const QString &text = {});
    void removeChoice(int q, int c);

    // ---- Archetypes ----
    int archetypeCount() const { return int(archetypes_.size()); }
    const QVector<OathArchetype> &archetypes() const { return archetypes_; }
    const OathArchetype &archetype(int arch) const { return archetypes_.at(arch); }
    QString archetypeDisplayName(int arch) const;
    int addArchetype(const QString &name);
    void renameArchetype(int arch, const QString &name);
    void removeArchetype(int arch); // only arch >= retailArchetypeCount

    // ---- Gift Equipment ----
    const QVector<quint16> &rankGifts(int arch, int tier) const {
        return archetypes_.at(arch).rankGifts.at(tier);
    }
    void setRankGifts(int arch, int tier, const QVector<quint16> &items);
    void addRankGift(int arch, int tier, quint16 itemId);
    void setRankGift(int arch, int tier, int index, quint16 itemId);
    void removeRankGift(int arch, int tier, int index);

    const QVector<quint16> &bonusGifts(int arch) const { return archetypes_.at(arch).bonusGifts; }
    void setBonusGifts(int arch, const QVector<quint16> &items);
    void addBonusGift(int arch, quint16 itemId);
    void setBonusGift(int arch, int index, quint16 itemId);
    void removeBonusGift(int arch, int index);

    // ---- Stat Bonuses ----
    qint8 statOffset(int arch, int stat) const { return archetypes_.at(arch).statOffsets.at(stat); }
    void setStatOffset(int arch, int stat, qint8 delta);

    // ---- Starting Squads & Custom Templates ----
    const StartingSquadSlot &magnusSlot() const { return magnusSlot_; }
    void setMagnusSlot(const StartingSquadSlot &slot);
    const StartingSquadSlot &oathSlot(int slot, int arch) const {
        return archetypes_.at(arch).oathSlots.at(slot);
    }
    void setOathSlot(int slot, int arch, const StartingSquadSlot &value);
    QByteArray retailTemplateRecord(int templateId) const;
    QByteArray effectiveSlotRecord(const StartingSquadSlot &slot, const QByteArray &baseEnemies = {}) const;

    const QVector<ExtraStartingSquad> &extraStartingSquads() const { return extraStartingSquads_; }
    const ExtraStartingSquad *findExtraStartingSquad(const QString &id) const;
    QString addExtraStartingSquad(ExtraStartingSquad squad);
    void updateExtraStartingSquad(const QString &id, const ExtraStartingSquad &squad);
    void removeExtraStartingSquad(const QString &id);

    const QVector<CustomRecruitmentTemplate> &customTemplates() const { return customTemplates_; }
    const CustomRecruitmentTemplate *findCustomTemplate(const QString &id) const;
    QString addCustomTemplate(const QString &name, const QByteArray &record);
    void updateCustomTemplate(const QString &id, const QByteArray &record);
    void renameCustomTemplate(const QString &id, const QString &name);
    void removeCustomTemplate(const QString &id);

    ResolvedGraduationTemplates resolveTemplates(const QByteArray &baseEnemies,
                                                 QByteArray *outEnemies = nullptr) const;
    void validate(const ClassData &classes, int itemCount,
                  const QSet<int> &deletedClasses = {},
                  const QSet<int> &deletedItems = {}) const;

    bool usesExpandedArchetypes() const { return archetypes_.size() > retailArchetypeCount; }
    bool usesExpandedQuestions() const;
    bool usesExpandedGifts() const;
    bool sceneOrDialogueModified() const;
    bool optionsModified() const;
    bool giftsModified() const;
    bool statOffsetsModified() const;
    bool squadsModified() const;
    bool archetypesModified() const;
    bool modified() const {
        return optionsModified() || giftsModified() || statOffsetsModified() ||
               squadsModified() || archetypesModified() || sceneOrDialogueModified();
    }
    void restoreRetail();

    QJsonObject json() const;
    void apply(const QJsonObject &obj);

  private:
    bool available_ = false;
    QVector<OathQuestion> questions_, originalQuestions_;
    QVector<OathArchetype> archetypes_, originalArchetypes_;
    StartingSquadSlot magnusSlot_{}, originalMagnusSlot_{};
    QVector<ExtraStartingSquad> extraStartingSquads_;
    QMap<int, QByteArray> retailStartingRecords_;
    QVector<CustomRecruitmentTemplate> customTemplates_;
};

} // namespace lordly
