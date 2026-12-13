#include "app/event_selection_controller.h"
#include "engine/event_authoring.h"

namespace lordly {
void EventSelectionController::reset(int row, int entry, int location) {
    const auto old = current_;
    const bool same = old.row == row && old.worldLocation == location && entry == filter_;
    current_ = {row};
    current_.worldLocation = location;
    filter_ = entry;
    int fallback = events_.isEmpty() ? -1 : 0;
    for (int i = 0; i < events_.size(); ++i) {
        const auto &e = events_[i];
        if (e.entry == entry) fallback = i;
        if (!same) continue;
        if (!old.authoredId.isEmpty() && e.authoredId == old.authoredId) {
            const auto &offsets = model_.at(i).stepOffsets;
            select(i, -1, offsets.contains(old.nodePath) ? old.nodePath : QVector<int>{});
            return;
        }
        if (old.authoredId.isEmpty() && e.authoredId.isEmpty() && e.entry == old.entryOffset) {
            select(i, old.instruction);
            return;
        }
    }
    select(fallback);
}

void EventSelectionController::select(int index, int offset, QVector<int> path) {
    EventSelection next{current_.row};
    next.worldLocation = current_.worldLocation;
    index_ = index >= 0 && index < events_.size() ? index : -1;
    if (index_ >= 0) {
        const auto &event = events_[index_];
        next.triggerGroup = event.group;
        next.entryOffset = event.entry;
        next.authoredId = event.authoredId;
        const auto &rule = model_.at(index_);
        if (!path.isEmpty())
            offset = rule.stepOffsets.value(path, event.entry);
        else if (!next.authoredId.isEmpty() && offset >= event.entry)
            path = EventAuthoring::stepPath(rule.tree, offset - event.entry);
        next.nodePath = std::move(path);
        next.instruction = offset < 0 ? event.entry : offset;
    } else
        next.instruction = offset;
    current_ = std::move(next);
    if (changed) changed();
}

void EventSelectionController::selectOffset(int offset) {
    int owner = -1, preceding = -1;
    for (int i = 0; i < events_.size(); ++i) {
        const auto &event = events_[i];
        if (event.entry == offset) {
            select(i, offset);
            return;
        }
        if (event.triggerInstructions.contains(offset)) owner = i;
        for (const auto &step : event.requirements + event.actions)
            if (step.instructions.contains(offset)) owner = i;
        if (event.entry < offset && (preceding < 0 || event.entry > events_[preceding].entry)) preceding = i;
    }
    if (owner < 0 && preceding >= 0 && !events_[preceding].authoredId.isEmpty()) owner = preceding;
    select(owner, offset);
}

void EventSelectionController::selectAuthored(QString id, QVector<int> path) {
    if (id.isEmpty()) return;
    for (int i = 0; i < events_.size(); ++i)
        if (events_[i].authoredId == id) {
            select(i, -1, std::move(path));
            return;
        }
}

void EventSelectionController::setSimulatorOpen(bool open) {
    if (open_ == open) return;
    open_ = open;
    if (changed) changed();
}
} // namespace lordly
