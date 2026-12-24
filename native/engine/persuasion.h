#pragma once
#include "engine/rom.h"
#include <QJsonObject>
#include <QMap>
#include <QVector>

namespace lordly {
struct PersuasionGroup {
    QString name;
    QVector<int> members;
};
struct PersuasionClassBehavior {
    int hpTarget = 1;          // 0 = bonus at high HP (healthy), 1 = bonus at low HP (weaken)
    int fleeHpPct = 30;        // 0..100 (% HP at or below which creature auto-flees; 0 = never)
    int counterattackPct = 30; // 0..100 (% chance to counterattack on failed Talk instead of fleeing)
    bool operator==(const PersuasionClassBehavior &) const = default;
};
// Starting Talk score (Table 1) and per-class HP/flee/counterattack rules (Table 2, resource 0x31D32C).
class Persuasion {
  public:
    void copyClass(int source, int target);
    static constexpr int ownerOffset = 0x214750, ownerSize = 0x13c;
    static constexpr int descriptorOffset = ownerSize - 32;
    static constexpr quint32 ownerAddress = 0x801d1480;
    static constexpr quint32 resourceBase = 0x594280;
    static constexpr quint32 retailTable2Key = 0x31D32CU;
    static QByteArray compiledCodeSha256();
    static QByteArray wrapCompiledOwner(const QByteArray &compiledCode, quint32 resourceOffset, quint32 allocation);
    static Persuasion load(const Rom &);
    const QVector<PersuasionGroup> &groups() const { return groups_; }
    QVector<PersuasionGroup> leaderGroups() const;
    QList<int> leaders() const { return rows_.keys(); }
    int score(int leader, int group) const;
    int groupFor(int member) const;
    const QMap<int, PersuasionClassBehavior> &classBehaviors() const { return classBehaviors_; }
    bool hasClassBehavior(int classId) const { return classBehaviors_.contains(classId); }
    PersuasionClassBehavior classBehavior(int classId) const;
    void setClassBehavior(int classId, const PersuasionClassBehavior &value);
    void removeClassBehavior(int classId);
    bool table2Modified() const { return classBehaviors_ != originalClassBehaviors_; }
    QByteArray table2Resource() const;
    QString unavailable() const { return unavailable_; }
    bool modified() const { return json() != original_; }
    void setScore(int leader, int group, int score);
    void addLeader(int leader);
    void setGroupScore(int leaderGroup, int targetGroup, int score);
    void editLeaderGroup(int group, const QString &name, const QVector<int> &members, int classCount);
    void addGroup(const QString &name, const QVector<int> &members, int copyGroup, int classCount);
    void editGroup(int group, const QString &name, const QVector<int> &members, int classCount);
    QJsonObject json() const;
    void apply(const QJsonObject &, int classCount);
    QByteArray runtime() const;
    QByteArray storage() const;
    quint32 installedOffset() const { return installedOffset_; }
    quint32 installedSize() const { return installedSize_; }
    quint32 installedTable2Offset() const { return installedTable2Offset_; }
    quint32 installedTable2Size() const { return installedTable2Size_; }

  private:
    QVector<PersuasionGroup> groups_;
    QVector<PersuasionGroup> leaderGroups_;
    QVector<int> fallback_;
    QMap<int, QVector<int>> rows_;
    QMap<int, PersuasionClassBehavior> classBehaviors_;
    QMap<int, PersuasionClassBehavior> originalClassBehaviors_;
    QJsonObject original_;
    QString unavailable_;
    quint32 installedOffset_ = 0, installedSize_ = 0;
    quint32 installedTable2Offset_ = 0, installedTable2Size_ = 0;
};
}
