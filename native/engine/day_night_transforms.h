#pragma once
#include "engine/rom.h"
#include <QJsonObject>
#include <QVector>

namespace lordly {

struct DayNightRule {
    int dayClass = 0;
    int nightClass = 0;
    bool daytimeSleep = false;
    bool swapPortrait = true;
    bool worldMapNightForm = false;
    bool operator==(const DayNightRule &) const = default;
};

class DayNightTransforms {
  public:
    static constexpr quint32 ownerOffset = 0x12FE58;
    static constexpr quint32 ownerAddress = 0x801DB718;
    static constexpr quint32 ownerSize = 1884;
    static constexpr quint32 worldCleanupOffset = 0x7E2E4;
    static constexpr quint32 worldCleanupAddress = 0x8019F354;
    static constexpr quint32 worldCleanupSize = 524;
    static constexpr int maxRules = 16;

    DayNightTransforms();

    static QVector<DayNightRule> retailDefaults();
    static DayNightRule genericLycanthropePreset();

    const QVector<DayNightRule> &rules() const { return rules_; }
    void setRules(const QVector<DayNightRule> &rules, int classCount = 255);
    bool hasRulePair(int dayClass, int nightClass) const;
    bool modified() const;

    void validate(int classCount = 255) const;
    QJsonObject json() const;
    static DayNightTransforms fromJson(const QJsonObject &object, int classCount = 255);

  private:
    QVector<DayNightRule> rules_;
};

} // namespace lordly
