#pragma once
#include "engine/project.h"
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QUndoStack>
#include <QWidget>
#include <functional>

namespace lordly {

class DayNightEditor final : public QWidget {
  public:
    DayNightEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                   QWidget *parent = nullptr);
    void refresh();

  protected:
    void showEvent(QShowEvent *event) override;

  private:
    void applyRules(const QVector<DayNightRule> &next, const QString &commandLabel);
    void addRule();
    void addGenericLycanthrope();
    void removeSelected();
    void restoreRetail();

    Project *project_ = nullptr;
    QUndoStack *undo_ = nullptr;
    std::function<void()> changed_;
    QTableWidget *table_ = nullptr;
    QPushButton *addButton_ = nullptr;
    QPushButton *lycanthropeButton_ = nullptr;
    QPushButton *removeButton_ = nullptr;
    QPushButton *restoreButton_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    bool updating_ = false;
};

} // namespace lordly
