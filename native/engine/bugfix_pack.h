#pragma once
#include "engine/rom.h"
#include <QJsonArray>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

namespace lordly {

struct BugfixDefinition {
    QString id;
    QString catalogNumber;
    int tier = 1;
    QString subgroup;
    QString title;
    QString summary;
    QString balanceWarning;
    QStringList scopes;
    int subBugCount = 1;
};

class BugfixPack {
  public:
    static const QVector<BugfixDefinition> &catalog();
    static const BugfixDefinition *find(const QString &id);
    static int totalVerifiedBugCount();
    static QSet<QString> tierIds(int tier);
    static QSet<QString> corePresetIds();
    static QSet<QString> recommendedPresetIds();

    static BugfixPack load(const Rom &rom);

    bool available() const { return unavailable_.isEmpty(); }
    QString unavailableReason() const { return unavailable_; }

    const QSet<QString> &enabled() const { return enabled_; }
    const QSet<QString> &loaded() const { return loaded_; }
    bool isEnabled(const QString &id) const { return enabled_.contains(id); }
    bool anyEnabled() const { return !enabled_.isEmpty(); }
    bool modified() const { return enabled_ != loaded_; }

    void setEnabled(const QString &id, bool on);
    void setEnabledSet(const QSet<QString> &ids);

    QJsonArray json() const;
    void apply(const QJsonArray &array);

  private:
    QSet<QString> enabled_;
    QSet<QString> loaded_;
    QString unavailable_;
};

} // namespace lordly
