#pragma once
#include "engine/project.h"
#include <QMap>
#include <QSet>
#include <QUndoStack>
#include <QWidget>
#include <functional>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QToolButton;

namespace lordly {

class BugfixEditor : public QWidget {
    Q_OBJECT
  public:
    BugfixEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                 QWidget *parent = nullptr);

    void refresh();
    bool focusBugfix(const QString &id);

  private:
    struct ItemRow {
        QString id;
        int tier = 1;
        QString searchHaystack;
        QWidget *container = nullptr;
        QCheckBox *checkbox = nullptr;
    };

    struct TierSection {
        int tier = 1;
        QWidget *box = nullptr;
        QCheckBox *master = nullptr;
        QLabel *countLabel = nullptr;
        QToolButton *expandButton = nullptr;
        QWidget *listContainer = nullptr;
        bool userExpanded = false;
        QMap<QString, QWidget *> subgroupHeaders;
    };

    void pushSet(const QString &label, const QSet<QString> &next);
    void applyFilter();

    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    QScrollArea *scroll_ = nullptr;
    QLineEdit *search_ = nullptr;
    QLabel *summary_ = nullptr;
    QLabel *notice_ = nullptr;
    QPushButton *coreBtn_ = nullptr;
    QPushButton *recommendedBtn_ = nullptr;
    QPushButton *resetBtn_ = nullptr;
    QPushButton *restoreBtn_ = nullptr;
    QMap<int, TierSection> tiers_;
    QVector<ItemRow> rows_;
};

} // namespace lordly
