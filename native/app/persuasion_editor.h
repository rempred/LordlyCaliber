#pragma once
#include "engine/project.h"
#include <QWidget>
#include <functional>
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QTableWidget;
class QUndoStack;
namespace lordly {
class PersuasionEditor : public QWidget {
  public:
    PersuasionEditor(Project *, QUndoStack *, std::function<void(const Encounters &, const QString &)>);
    void refresh();
  private:
    void showSelection();
    void editGroup(bool leader, bool create);
    void refreshTable2();
    void addTable2Class(int presetClassId = -1);
    void removeTable2Class();
    void restoreTable2Defaults();
    void updateSimulator();
    int selectedLeader() const;
    void commit(const Persuasion &, const QString &);
    Project *project_;
    std::function<void(const Encounters &, const QString &)> commit_;
    QLabel *notice_;
    QPlainTextEdit *members_;
    QTableWidget *table_;
    QPushButton *addLeader_, *editLeader_, *addTarget_, *editTarget_;
    QPushButton *fixVanillaFallback_ = nullptr;
    QTableWidget *table2_ = nullptr;
    QPushButton *t2Add_ = nullptr, *t2AddOgre_ = nullptr, *t2Remove_ = nullptr, *t2Restore_ = nullptr;
    QComboBox *simLeader_ = nullptr, *simTarget_ = nullptr;
    QSlider *simHp_ = nullptr;
    QLabel *simHpValue_ = nullptr, *simResult_ = nullptr;
    bool updatingTable2_ = false;
};
} // namespace lordly
