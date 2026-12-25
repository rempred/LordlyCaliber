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

struct OathOption {
    QString text;
    std::array<quint8, 5> scores{};
};

struct StartingSquadSlot {
    QString customTemplateId;
    int retailTemplateId = -1;
    QByteArray editedRecord;
    bool operator==(const StartingSquadSlot &o) const = default;
};

struct CustomRecruitmentTemplate {
    QString id;
    QString name;
    QByteArray record;
    bool operator==(const CustomRecruitmentTemplate &o) const = default;
};

struct ResolvedGraduationTemplates {
    int magnusTemplateId = 400;
    std::array<std::array<int, 4>, 4> oathTemplateIds{}; // [slot 0..3][arch 0..3]
    QMap<QString, int> customTemplateIds;                // custom id -> 0-based enemyData index
    bool usesIndependent = false;
    bool remapsStoryInterpreter = false;
};

class GraduationOath {
  public:
    static constexpr int questionCount = 6;
    static constexpr int optionsPerQuestion = 6;
    static constexpr int optionCount = questionCount * optionsPerQuestion; // 36
    static constexpr int archetypeCount = 4;
    static constexpr int rankTierCount = 3;
    static constexpr int giftSlotsPerTier = 4;
    static constexpr int bonusSlotsPerArchetype = 2;
    static constexpr int statCount = 8;
    static constexpr int oathSquadSlots = 4;
    static constexpr int retailMagnusTemplate = 400;
    static constexpr int retailOathBaseTemplate = 430;
    static constexpr quint16 emptyGift = 0xFFFF;

    static constexpr quint32 optionsRomOffset = 0x2A82D0;
    static constexpr quint32 rankGiftsRomOffset = 0x2A88B4;
    static constexpr quint32 bonusGiftsRomOffset = 0x2A8914;
    static constexpr quint32 statOffsetsRomOffset = 0x24BAF8;

    static GraduationOath load(const Rom &rom);
    static QString questionPrompt(int questionIndex);
    static QString archetypeName(int arch);
    static QString statName(int stat);
    static QString oathSlotName(int slot);
    static int retailOathTemplateId(int slot, int arch) {
        return retailOathBaseTemplate + arch * 4 + slot;
    }

    bool available() const { return available_; }
    const std::array<OathOption, optionCount> &options() const { return options_; }
    void setOption(int index, const OathOption &option);

    const std::array<std::array<quint16, giftSlotsPerTier>, archetypeCount * rankTierCount> &rankGifts() const {
        return rankGifts_;
    }
    quint16 rankGift(int arch, int tier, int slot) const { return rankGifts_[arch * 3 + tier][slot]; }
    void setRankGift(int arch, int tier, int slot, quint16 itemId);

    const std::array<std::array<quint16, bonusSlotsPerArchetype>, archetypeCount> &bonusGifts() const {
        return bonusGifts_;
    }
    quint16 bonusGift(int arch, int slot) const { return bonusGifts_[arch][slot]; }
    void setBonusGift(int arch, int slot, quint16 itemId);

    const std::array<std::array<qint8, statCount>, archetypeCount> &statOffsets() const {
        return statOffsets_;
    }
    qint8 statOffset(int arch, int stat) const { return statOffsets_[arch][stat]; }
    void setStatOffset(int arch, int stat, qint8 delta);

    const StartingSquadSlot &magnusSlot() const { return magnusSlot_; }
    void setMagnusSlot(const StartingSquadSlot &slot);
    const StartingSquadSlot &oathSlot(int slot, int arch) const { return oathSlots_[slot][arch]; }
    void setOathSlot(int slot, int arch, const StartingSquadSlot &value);
    QByteArray retailTemplateRecord(int templateId) const;
    QByteArray effectiveSlotRecord(const StartingSquadSlot &slot, const QByteArray &baseEnemies = {}) const;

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

    bool optionsModified() const;
    bool giftsModified() const;
    bool statOffsetsModified() const;
    bool squadsModified() const;
    bool modified() const {
        return optionsModified() || giftsModified() || statOffsetsModified() || squadsModified();
    }
    void restoreRetail();

    QJsonObject json() const;
    void apply(const QJsonObject &obj);

  private:
    bool available_ = false;
    std::array<OathOption, optionCount> options_{}, originalOptions_{};
    std::array<std::array<quint16, giftSlotsPerTier>, archetypeCount * rankTierCount> rankGifts_{},
        originalRankGifts_{};
    std::array<std::array<quint16, bonusSlotsPerArchetype>, archetypeCount> bonusGifts_{},
        originalBonusGifts_{};
    std::array<std::array<qint8, statCount>, archetypeCount> statOffsets_{}, originalStatOffsets_{};
    StartingSquadSlot magnusSlot_{}, originalMagnusSlot_{};
    std::array<std::array<StartingSquadSlot, archetypeCount>, oathSquadSlots> oathSlots_{},
        originalOathSlots_{};
    QMap<int, QByteArray> retailStartingRecords_;
    QVector<CustomRecruitmentTemplate> customTemplates_;
};

} // namespace lordly
