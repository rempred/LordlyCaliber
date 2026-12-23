#pragma once
#include "engine/project.h"
#include <QUndoStack>
#include <QWidget>
#include <functional>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;

namespace lordly {

class ClassDayNightWidget final : public QWidget {
  public:
    ClassDayNightWidget(Project *project, QUndoStack *undo, std::function<void()> changed,
                        std::function<void(int)> jumpToClass, QWidget *parent = nullptr);
    void selectClass(int classId);
    void refresh();

  private:
    void applyRules(const QVector<DayNightRule> &next, const QString &commandLabel);
    void onRoleChanged();
    void onFieldEdited();
    void openManageDialog();

    Project *project_ = nullptr;
    QUndoStack *undo_ = nullptr;
    std::function<void()> changed_;
    std::function<void(int)> jumpToClass_;
    int classId_ = -1;
    bool updating_ = false;

    QComboBox *role_ = nullptr;
    QComboBox *partner_ = nullptr;
    QPushButton *jumpBtn_ = nullptr;
    QComboBox *worldMapForm_ = nullptr;
    QCheckBox *daytimeSleep_ = nullptr;
    QCheckBox *swapPortrait_ = nullptr;
    QPushButton *lycanPresetBtn_ = nullptr;
    QPushButton *manageAllBtn_ = nullptr;
    QLabel *statusLabel_ = nullptr;
};

} // namespace lordly
