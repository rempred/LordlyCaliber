#pragma once
#include "app/scene_launch_session.h"
#include <QObject>
class QComboBox;
class QPushButton;
class QLabel;
class QVBoxLayout;

namespace lordly {
class SceneLaunchSettings : public QObject {
    Q_OBJECT
  public:
    explicit SceneLaunchSettings(SceneLaunchSession &launch) : launch_(launch) {}
    void build(QVBoxLayout *, const Rom &);
    void reset();
    void populate();
    void selectEvent(int row, int requestOffset);
    void enableSave();
    void setClasses(const ClassData &);
    void setImported(bool);
    SceneLaunchPlan selectedPlan(bool imported);
    std::array<StoryCastMember, 5> cast();
  signals:
    void changed();
    void contextChanged();

  private:
    SceneLaunchSession &launch_;
    QWidget *storyCastUi_;
    std::array<QComboBox *, 5> storyCast_{}, storySecondary_{};
    QPushButton *savedCast_, *armyCast_;
    bool armyCastActive_ = true;
    void loadArmyCast();
    QLabel *castSource_;
    QWidget *launchContextUi_;
    QComboBox *launchContext_;
    QPushButton *sampleFlagsButton_;
};
} // namespace lordly
