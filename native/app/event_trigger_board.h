#pragma once
#include "app/event_rule_card.h"
#include <QMap>
#include <QSet>
#include <QWidget>

class QComboBox;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;

namespace lordly {

class Project;

// Six-swimlane collapsible visual trigger board for mission and global event rows.
class EventTriggerBoard final : public QWidget {
    Q_OBJECT
  public:
    explicit EventTriggerBoard(QWidget *parent = nullptr);
    void setProject(Project *project) { project_ = project; }
    void setRules(int row, bool authoringSupported, bool singleGroup,
                  const QVector<EventRuleCard::Info> &cards);
    int selectedEventIndex() const { return selectedIndex_; }
    void setTriggerFilter(QString trigger);
    void selectEventIndex(int eventIndex);
    bool isGroupCollapsed(int group) const { return collapsedGroups_.contains(group); }
    void setGroupCollapsed(int group, bool collapsed);

  signals:
    void ruleSelected(int eventIndex);
    void addRuleRequested(int group);
    void editRuleRequested(int eventIndex);
    void copyRuleRequested(int eventIndex);
    void convertRuleRequested(int eventIndex);
    void toggleDisabledRequested(int eventIndex);
    void moveRuleRequested(int eventIndex, int delta);
    void flagClicked(int flagId);
    void sceneClicked(int selector, int requestOffset);
    void openSharedDefeatRequested();

  private:
    void rebuild(bool preserveScroll = true);
    Project *project_ = nullptr;
    int row_ = -1;
    bool authoringSupported_ = false;
    bool singleGroup_ = false;
    int selectedIndex_ = -1;
    bool teardownExpanded_ = false;
    QString triggerFilter_;
    QVector<EventRuleCard::Info> cards_;
    QVector<EventRuleCard *> cardWidgets_;
    QMap<int, QWidget *> laneBodies_;
    QMap<int, QLabel *> laneChevrons_;
    QSet<int> collapsedGroups_{-1};
    QComboBox *originFilter_ = nullptr;
    QLineEdit *searchEdit_ = nullptr;
    QScrollArea *scroll_ = nullptr;
    QWidget *container_ = nullptr;
    QVBoxLayout *lanesLayout_ = nullptr;
};

} // namespace lordly
