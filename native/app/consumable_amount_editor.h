#pragma once
#include <QGroupBox>
#include <QJsonObject>
class QSpinBox;
class QCheckBox;
class QLabel;
class QPushButton;
namespace lordly {
class PendingEdits;
class ConsumableEditSession;
class ConsumableAmountEditor : public QGroupBox {
  public:
    ConsumableAmountEditor(ConsumableEditSession &session, QLabel *notice);
    void select(int item, bool advanced);

  private:
    void rememberDraft();
    void refresh();
    bool apply(int item, bool restore = false);
    int selected_ = -1, previousItem_ = -1;
    bool advanced_ = false, refreshing_ = false;
    ConsumableEditSession &session_;
    QJsonObject definition_;
    PendingEdits *pending_;
    QLabel *notice_, *minimumLabel_, *maximumLabel_, *originalNote_;
    QSpinBox *minimum_, *maximum_;
    QCheckBox *description_;
    QPushButton *apply_, *restore_, *discard_;
};
} // namespace lordly
