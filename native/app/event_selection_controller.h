#pragma once
#include "app/event_row_presentation.h"
#include <functional>

namespace lordly {
struct EventSelection {
    int row = -1, triggerGroup = -1, entryOffset = -1;
    QString authoredId;
    QVector<int> nodePath;
    int worldLocation = -1;
    int instruction = -1;
    bool operator==(const EventSelection &) const = default;
};

class EventSelectionController {
  public:
    EventSelectionController(const QVector<StoryEvent> &events, const EventRowPresentationModel &model)
        : events_(events), model_(model) {}
    const EventSelection &current() const { return current_; }
    int index() const { return index_; }
    void reset(int row, int entry, int location);
    void select(int index, int offset = -1, QVector<int> path = {});
    void selectOffset(int offset);
    void selectAuthored(QString id, QVector<int> path = {});
    void setSimulatorOpen(bool open);
    bool simulatorOpen() const { return open_; }
    std::function<void()> changed;

  private:
    const QVector<StoryEvent> &events_;
    const EventRowPresentationModel &model_;
    EventSelection current_;
    int index_ = -1, filter_ = -1;
    bool open_ = false;
};
} // namespace lordly
