#pragma once
#include "engine/project.h"
#include "engine/project_references.h"
#include <QSet>
#include <QWidget>
#include <functional>
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;
class QUndoStack;
namespace lordly {
class PendingEdits;
class StoryFlagsEditor : public QWidget {
    Q_OBJECT
  public:
    StoryFlagsEditor(Project *project, QUndoStack *undo, std::function<void()> changed = {},
                     std::function<void(const EditLocation &)> navigate = {},
                     QWidget *parent = nullptr);
    void selectFlag(int id);
    int selectedFlag() const;
    void setScenarioFilter(int row, const QSet<int> &usedFlags, bool selectFilter = false);
    QTableWidget *catalog() const { return table_; }

  protected:
    void showEvent(QShowEvent *) override;

  private:
    void reloadCatalog(int preferredFlag = -1);
    void applyFilter();
    void inspectSelected();
    void createCustomFlag();
    void applyNameOrNote();
    QString savedName(int id) const;
    SceneEvents draftCandidate() const;
    PendingEdits *pending_;
    QMap<int, QString> drafts_;
    void deleteCustomFlag();
    void commitEvents(const SceneEvents &next, const QString &label);

    Project *project_ = nullptr;
    QUndoStack *undo_ = nullptr;
    std::function<void()> changed_;
    std::function<void(const EditLocation &)> navigate_;
    QComboBox *filter_ = nullptr;
    QLineEdit *search_ = nullptr;
    QTableWidget *table_ = nullptr;
    QPushButton *createBtn_ = nullptr, *deleteBtn_ = nullptr;
    QLabel *titleLabel_ = nullptr, *scopeLabel_ = nullptr, *statusLabel_ = nullptr;
    QLabel *nameFieldLabel_ = nullptr;
    QLineEdit *nameEdit_ = nullptr;
    QPushButton *applyNameBtn_ = nullptr;
    QCheckBox *startsOnCheck_ = nullptr;
    QListWidget *producers_ = nullptr, *consumers_ = nullptr;
    QPushButton *openProducerBtn_ = nullptr, *openConsumerBtn_ = nullptr;
    QPushButton *useInEventBtn_ = nullptr;
    int scenarioFilterRow_ = -1;
    QSet<int> scenarioFlags_;
    bool refreshing_ = false;
};
} // namespace lordly
