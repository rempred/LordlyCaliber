#pragma once
#include "engine/eset.h"
#include <QMap>
#include <QWidget>
#include <functional>
class QComboBox;
class QSpinBox;
class QPushButton;
class QLabel;
namespace lordly {
class SquadTriggerEditor : public QWidget {
  public:
    explicit SquadTriggerEditor(const QString &suffix, QWidget *parent = nullptr);
    void setLookupNames(QMap<int, QString> sites, QMap<int, QString> squads);
    void refresh(const Eset &, int id, bool privateTrigger, int referenceCount = 1,
                 bool nativeScriptProtected = false);
    void setPicking(bool on, bool second = false);
    std::function<void(int)> selected;
    std::function<void(int, bool)> create;
    std::function<void(const QByteArray &)> changed;
    std::function<void(bool)> picking;

  private:
    QString formatConditionLabel(const Eset &e, int id) const;
    void editArea(int index);
    void populateSiteCombo(QComboBox *combo, int current, bool allowNone) const;
    QComboBox *existing_, *type_, *targetCombo_;
    QComboBox *pairSites_[2] = {nullptr, nullptr};
    QComboBox *multiSites_[8] = {nullptr, nullptr, nullptr, nullptr,
                                 nullptr, nullptr, nullptr, nullptr};
    QSpinBox *bounds_[4], *count_, *hour_;
    QWidget *area_, *threshold_, *hourRow_, *targetRow_, *pairSiteRow_, *multiSiteRow_;
    QLabel *targetLabel_;
    QPushButton *pick_;
    QLabel *help_, *scope_, *bugfixNote_ = nullptr;
    QMap<int, QString> sites_, squads_;
    QByteArray record_;
    bool loading_ = false;
};
} // namespace lordly
