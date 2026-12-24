#pragma once
#include <QGroupBox>
#include <QJsonObject>
#include <functional>
class QSpinBox;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QLabel;
namespace lordly {
class Project;
class ConsumableStepInspector : public QGroupBox {
  public:
    ConsumableStepInspector(Project *project, std::function<void(QJsonObject)> edited);
    void select(int item, int identity, const QJsonObject &node);

  private:
    void editSelectedStep(bool changeKind);
    Project *project_;
    std::function<void(QJsonObject)> edited_;
    QJsonObject node_;
    bool stepBusy_ = false;
    int selected_ = -1, identity_ = -1, rangeStickyItem_ = -1, rangeStickyId_ = -1;
    QLabel *stepEmptyHint_, *stepKindLabel_, *stepChoiceLabel_, *stepLowLabel_, *stepHelp_;
    QWidget *stepFormWidget_;
    QFormLayout *stepForm_;
    QComboBox *stepKind_, *stepChoice_;
    QComboBox *stepFlagState_, *stepTimeMode_;
    QSpinBox *stepLow_, *stepHigh_, *stepValue_, *stepItemCount_;
    QCheckBox *stepRandomRange_, *stepPercent_, *stepInvert_;
};
} // namespace lordly
