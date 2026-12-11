#pragma once
#include "engine/event_flow.h"
#include "engine/event_simulator.h"
#include <QFrame>
#include <functional>

class QLabel;
class QPushButton;
class QHBoxLayout;

namespace lordly {

class EventRuleCard final : public QFrame {
    Q_OBJECT
  public:
    struct Info {
        int eventIndex = -1;
        int entry = -1;
        int group = -1;
        int ruleIndex = -1;
        QString authoredId;
        QString title;
        QString targetLabel;
        QString whenSummary;
        QString doSummary;
        bool isRetail = true;
        bool disabled = false;
        bool liftable = false;
        QVector<QPair<int, QString>> flagsRead;
        QVector<QPair<int, QString>> flagsWritten;
        QVector<QPair<int, int>> scenes; // (selector, requestOffset)
    };

    explicit EventRuleCard(const Info &info, QWidget *parent = nullptr);
    int eventIndex() const { return info_.eventIndex; }
    int entry() const { return info_.entry; }
    const QString &authoredId() const { return info_.authoredId; }
    void setSelected(bool selected);
    void setSimulationState(int state, const QString &badgeText = {}); // 0=none, 1=matched, 2=skipped

  signals:
    void clicked(int eventIndex);
    void editRequested(int eventIndex);
    void convertRequested(int eventIndex);
    void toggleDisabledRequested(int eventIndex);
    void moveRequested(int eventIndex, int delta);
    void testRequested(int eventIndex);
    void flagClicked(int flagId);
    void sceneClicked(int selector, int requestOffset);

  protected:
    void mousePressEvent(QMouseEvent *event) override;

  private:
    void updateStyle();
    Info info_;
    bool selected_ = false;
    int simState_ = 0;
    QLabel *simBadge_ = nullptr;
};

} // namespace lordly
