#pragma once
#include "engine/change_report.h"
#include <QWidget>
#include <functional>
class QComboBox;
class QLineEdit;
class QTableWidget;
class QLabel;
class QCheckBox;
class QUndoStack;
class QPushButton;
class QTabWidget;
namespace lordly {
class Project;
class NamesTextEditor final : public QWidget {
  public:
    NamesTextEditor(Project *,QUndoStack *,std::function<void()> changed,
                    QWidget *parent=nullptr,
                    std::function<void(const EditLocation &)> navigate={});
    QWidget *descriptions() const { return descriptions_; }
    void addDialogueTab(QWidget *tab, const QString &title = "Town & System Dialogue");
  private:
    QTabWidget *pages_ = nullptr;
    QWidget *descriptions_;
    void refresh();
    void selection();
    void applyName();
    void addName();
    void removeName();
    void filter();
    void jumpToEditor();
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    std::function<void(const EditLocation &)> navigate_;
    QComboBox *kind_;
    QLineEdit *search_,*text_;
    QTableWidget *table_;
    QLabel *scope_,*error_;
    QCheckBox *shared_;
    QPushButton *add_,*remove_,*jump_=nullptr;
    bool loading_=false;
};
}
