#pragma once
#include "engine/event_flow.h"
#include <QJsonObject>

namespace lordly {
class Project;

struct ChartAddress {
    int row = -1, offset = -1;
    QString tree;
    QVector<int> path; // Child indices in the authored tree editor.
    int gate = -1;
    bool gateControl = false;
    bool gateReversed = false;
};
struct ChartFlag {
    int id;
    QString use;
};
struct ChartStep {
    QString title;
    ChartAddress address;
    QVector<ChartFlag> flags;
    bool decision = false;
    QVector<int> instructions;
    QString detail;
    int scene = -1;
    bool reachable = true;
    QStringList answers;
    QVector<int> decisionPath;
};
struct ChartEdge {
    int from, to;
    QString label;
};
struct ChartEvent {
    QString section, trigger, title;
    ChartAddress address;
    QVector<ChartStep> steps;
    QVector<ChartEdge> edges;
    int group = -1;
    bool automatic = false;
    QVector<QPair<QString, int>> sections; // Named entry points for the compact outline.
};
struct EventRuleSummary {
    int eventIndex = -1;
    int entry = -1;
    int group = -1;
    int ruleIndex = -1;
    QString authoredId;
    QString title;
    QString targetLabel;
    QString whenSummary;
    QString doSummary;
    QString trigger;
    int target = -1;
    QString branchSummary;
    QStringList details;
    bool isRetail = true;
    bool disabled = false;
    bool liftable = false;
    bool startsBattle = false;
    QVector<QPair<int, QString>> flagsRead;
    QVector<QPair<int, QString>> flagsWritten;
    QVector<QPair<int, int>> scenes; // (selector, requestOffset)
};

struct EventOutlineItem {
    QVector<int> path;
    QString label;
    bool reachable = true;
    int scene = -1, request = -1, flag = -1;
};

struct EventRulePresentation {
    EventRuleSummary summary;
    QJsonObject tree;
    ChartEvent graph;
    QVector<EventOutlineItem> outline;
    QMap<QVector<int>, int> stepOffsets;
    bool fallsThrough = false;
};

// Immutable snapshot of the row in EventFlow order. All offsets are row-relative.
class EventRowPresentationModel {
  public:
    static QVector<StoryEvent> readEvents(Project &, int row);
    EventRowPresentationModel() = default;
    EventRowPresentationModel(Project &, int row, const QVector<StoryEvent> &);
    const EventRulePresentation &at(int index) const { return rules_.at(index); }
    int size() const { return int(rules_.size()); }

  private:
    QVector<EventRulePresentation> rules_;
};
} // namespace lordly
