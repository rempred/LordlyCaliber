#include "engine/day_night_transforms.h"
#include <QJsonArray>
#include <QSet>
#include <cmath>

namespace lordly {
namespace {
int strictInt(const QJsonObject &obj, const char *key) {
    if (!obj.contains(key))
        throw Error(QString("Day/night transform rule is missing %1").arg(key));
    const auto v = obj.value(key);
    if (!v.isDouble() || !std::isfinite(v.toDouble()) || v.toDouble() != std::floor(v.toDouble()))
        throw Error(QString("Day/night transform %1 must be an integer").arg(key));
    return v.toInt();
}
bool strictBool(const QJsonObject &obj, const char *key, bool fallback) {
    if (!obj.contains(key))
        return fallback;
    const auto v = obj.value(key);
    if (!v.isBool())
        throw Error(QString("Day/night transform %1 must be a boolean").arg(key));
    return v.toBool();
}
} // namespace

DayNightTransforms::DayNightTransforms() : rules_(retailDefaults()) {}

QVector<DayNightRule> DayNightTransforms::retailDefaults() {
    return {
        // Biske: Lycanthrope (0x5F) <-> Werewolf (0x60), human on World Map, swaps portrait.
        {95, 96, false, true, false},
        // Vampire: Coffin (0x2C) <-> Vampire (0x2B), sleeps in day, awake Vampire on World Map.
        {44, 43, true, false, true},
    };
}

DayNightRule DayNightTransforms::genericLycanthropePreset() {
    // Retail unused Generic Lycanthrope (0x03) <-> Generic Werewolf (0x2A).
    return {3, 42, false, true, false};
}

void DayNightTransforms::setRules(const QVector<DayNightRule> &rules, int classCount) {
    DayNightTransforms candidate;
    candidate.rules_ = rules;
    candidate.validate(classCount);
    rules_ = std::move(candidate.rules_);
}

bool DayNightTransforms::hasRulePair(int dayClass, int nightClass) const {
    for (const auto &r : rules_)
        if (r.dayClass == dayClass && r.nightClass == nightClass)
            return true;
    return false;
}

bool DayNightTransforms::modified() const {
    return rules_ != retailDefaults();
}

void DayNightTransforms::validate(int classCount) const {
    if (rules_.size() > maxRules)
        throw Error(QString("Day/night transforms support at most %1 rules").arg(maxRules));
    const int limit = qMin(classCount, 255);
    QSet<int> used;
    for (int i = 0; i < rules_.size(); ++i) {
        const auto &r = rules_[i];
        if (r.dayClass < 1 || r.dayClass >= limit)
            throw Error(QString("Day/night rule %1 has invalid day class %2 (must be 1..%3)")
                            .arg(i + 1)
                            .arg(r.dayClass)
                            .arg(limit - 1));
        if (r.nightClass < 1 || r.nightClass >= limit)
            throw Error(QString("Day/night rule %1 has invalid night class %2 (must be 1..%3)")
                            .arg(i + 1)
                            .arg(r.nightClass)
                            .arg(limit - 1));
        if (r.dayClass == r.nightClass)
            throw Error(QString("Day/night rule %1 must use two distinct classes").arg(i + 1));
        if (used.contains(r.dayClass))
            throw Error(QString("Class %1 appears in more than one day/night transform rule")
                            .arg(r.dayClass));
        used.insert(r.dayClass);
        if (used.contains(r.nightClass))
            throw Error(QString("Class %1 appears in more than one day/night transform rule")
                            .arg(r.nightClass));
        used.insert(r.nightClass);
    }
}

QJsonObject DayNightTransforms::json() const {
    QJsonArray list;
    for (const auto &r : rules_) {
        list.append(QJsonObject{
            {"dayClass", r.dayClass},
            {"nightClass", r.nightClass},
            {"daytimeSleep", r.daytimeSleep},
            {"swapPortrait", r.swapPortrait},
            {"worldMapNightForm", r.worldMapNightForm},
        });
    }
    return {{"schemaVersion", 1}, {"rules", list}};
}

DayNightTransforms DayNightTransforms::fromJson(const QJsonObject &object, int classCount) {
    if (object.contains("schemaVersion") && object["schemaVersion"].toInt() != 1)
        throw Error("Unsupported day/night transform schema version");
    if (!object.contains("rules") || !object["rules"].isArray())
        throw Error("Day/night transforms must contain a rules array");
    QVector<DayNightRule> parsed;
    for (const auto &v : object["rules"].toArray()) {
        if (!v.isObject())
            throw Error("Each day/night transform rule must be an object");
        const auto row = v.toObject();
        DayNightRule r;
        r.dayClass = strictInt(row, "dayClass");
        r.nightClass = strictInt(row, "nightClass");
        r.daytimeSleep = strictBool(row, "daytimeSleep", false);
        r.swapPortrait = strictBool(row, "swapPortrait", !r.daytimeSleep);
        r.worldMapNightForm = strictBool(row, "worldMapNightForm", r.daytimeSleep);
        parsed.append(r);
    }
    DayNightTransforms result;
    result.setRules(parsed, classCount);
    return result;
}

} // namespace lordly
