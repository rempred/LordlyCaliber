#pragma once
#include "engine/project.h"
#include <QWidget>
#include <functional>
class QUndoStack;
class QListWidget;
class QLineEdit;
class QComboBox;
class QSpinBox;
class QLabel;
class QTableWidget;
class QCheckBox;
class QPushButton;
class QShowEvent;
class QVBoxLayout;
class QTableView;
class QSplitter;
class QStackedLayout;
namespace lordly {
class DescriptionPanel;
class AttackUsageModel;
class EffectPreviewWidget;
class AttackEditor : public QWidget {
    Q_OBJECT
  public:
    AttackEditor(Project *, QUndoStack *, std::function<void()>, QWidget *parent = nullptr);
    void selectAttack(int);
    QListWidget *catalog() const { return list_; }
    QLineEdit *searchField() const { return search_; }
    QComboBox *categoryFilter() const { return categoryFilter_; }
  signals:
    void editCaption(int attackId);
    void editAnimation(int classId, int attackId);

  protected:
    void showEvent(QShowEvent *) override;

  private:
    void buildRules(QVBoxLayout *);
    void showRules(const Attack &);
    void buildPresentation(QSplitter *);
    void showPresentation(int id);
    void refresh();
    void filter();
    void showAttack();
    void updateEffectStage();
    void updateMotionSummary();
    void edit(const QString &, const std::function<void(Attack &)> &);
    void publish(const AttackData &, const QString &);
    void rename();
    void create(bool copy);
    void showUsers();
    void assignClass();
    void preview();
    void openPresentation(bool compose);
    int selected() const;
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    bool refreshing_ = false;
    QListWidget *list_;
    QLineEdit *search_;
    QComboBox *categoryFilter_ = nullptr;
    QLabel *capacity_, *name_, *shared_, *relationship_, *typeHelp_, *elementHelp_, *targetHelp_,
        *nativeStatus_, *nativeAfter_, *advanced_, *notice_, *playback_, *healingBugfixNote_ = nullptr;
    QLabel *bannerPreview_ = nullptr, *bannerStatus_ = nullptr, *effectSummary_ = nullptr;
    DescriptionPanel *descriptionPanel_ = nullptr;
    QLabel *motionSummary_ = nullptr;
    EffectPreviewWidget *stage_;
    QStackedLayout *pages_;
    QPushButton *resetCaption_ = nullptr, *resetEffect_ = nullptr, *composeEffect_ = nullptr;
    QPushButton *editEffectButton_ = nullptr;
    QWidget *details_, *effectPanel_, *amountPanel_, *conditionPanel_, *afterPanel_, *strikePanel_;
    QComboBox *type_, *scaling_, *element_, *effect_, *calculation_, *side_, *pattern_, *status_,
        *condition_, *after_, *basis_, *previewClass_, *playbackMode_;
    QSpinBox *power_, *chance_, *afterPercent_, *strikeCount_;
    QVector<QCheckBox *> cells_;

    QTableView *users_;
    AttackUsageModel *usage_;
    QTableWidget *spellLinks_;
    QWidget *spellPanel_;
};
} // namespace lordly
