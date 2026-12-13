#pragma once
#include <QWidget>
class QLabel;
class QPushButton;
namespace lordly {
class ConsumableEditSession;
class ConsumableAnimationPanel : public QWidget {
  public:
    ConsumableAnimationPanel(ConsumableEditSession &session, QLabel *notice);
    void select(int item);

  private:
    int selected_ = -1;
    ConsumableEditSession &session_;
    QLabel *notice_, *visualName_;
    QPushButton *assignUse_, *editVisual_, *restoreVisual_;
};
} // namespace lordly
