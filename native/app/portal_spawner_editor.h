#pragma once
#include "engine/project.h"
#include <QWidget>
#include <array>
#include <functional>

class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QUndoStack;

namespace lordly {
class SquadMembersEditor;

class PortalSpawnerEditor : public QWidget {
  public:
    PortalSpawnerEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                        QWidget *parent = nullptr);
    void refresh();

  private:
    void showWave();
    void applyChanges();
    void restoreDefaults();

    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    std::array<QSpinBox *, 4> hours_{};
    QComboBox *waveSelector_ = nullptr;
    QSpinBox *mapX_ = nullptr;
    QSpinBox *mapZ_ = nullptr;
    QSpinBox *esetNode_ = nullptr;
    QSpinBox *strategy_ = nullptr;
    QSpinBox *facing_ = nullptr;
    QSpinBox *roster0_ = nullptr;
    QSpinBox *roster1_ = nullptr;
    QSpinBox *dropId_ = nullptr;
    SquadMembersEditor *members_ = nullptr;
    QLabel *notice_ = nullptr;
    bool loading_ = false;
};
} // namespace lordly
