#pragma once
#include "app/event_rule_card.h"
#include "engine/event_simulator.h"
#include <QMap>
#include <QSet>
#include <QWidget>

class QComboBox;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;

namespace lordly {

// Six-swimlane collapsible visual trigger board for mission and global event rows.
class EventTriggerBoard final : public QWidget {
    Q_OBJECT
  public:
    explicit EventTriggerBoard(QWidget *parent = nullptr);
    void setRules(int row, bool authoringSupported, bool singleGroup,
                  const QVector<EventRuleCard::Info> &cards);
    int selectedEventIndex() const { return selectedIndex_; }
    void setTriggerFilter(QString trigger);
    void selectEventIndex(int eventIndex);
    void applySimulation(const EventSimulationResult &result);
    void clearSimulation();

  signals:
    void ruleSelected(int eventIndex);
    void addRuleRequested(int group);
    void editRuleRequested(int eventIndex);
    void convertRuleRequested(int eventIndex);
    void toggleDisabledRequested(int eventIndex);
    void moveRuleRequested(int eventIndex, int delta);
    void testRuleRequested(int eventIndex);
    void flagClicked(int flagId);
    void sceneClicked(int selector, int requestOffset);

  private:
    void rebuild();
    int row_ = -1;
    bool authoringSupported_ = false;
    bool singleGroup_ = false;
    int selectedIndex_ = -1;
    QString triggerFilter_;
    QMap<int,QPair<int,QString>> badges_;
    QVector<EventRuleCard::Info> cards_;
    QVector<EventRuleCard *> cardWidgets_;
    QSet<int> collapsedGroups_;
    QComboBox *originFilter_ = nullptr;
    QLineEdit *searchEdit_ = nullptr;
    QScrollArea *scroll_ = nullptr;
    QWidget *container_ = nullptr;
    QVBoxLayout *lanesLayout_ = nullptr;
};

} // namespace lordly
