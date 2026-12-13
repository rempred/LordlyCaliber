#include "app/consumable_edit_session.h"
#include "app/consumable_assignment.h"
#include "app/content_refresh.h"

namespace lordly {
namespace {
class EffectCommand final : public DomainUndoCommand {
  public:
    EffectCommand(Project *project, Project before, Project after, int itemId = -1,
                  int step = -1)
        : DomainUndoCommand("Edit consumable effect", Domain::Consumables), project_(project), before_(std::move(before)),
          after_(std::move(after)), itemId_(itemId), step_(step) {}
    void undo() override {
        *project_ = before_;
    }
    void redo() override {
        *project_ = after_;
    }
    int id() const override {
        return step_ < 0 ? -1 : 0x4C435452;
    }
    bool mergeWith(const QUndoCommand *other) override {
        const auto *next = dynamic_cast<const EffectCommand *>(other);
        if (!next || next->project_ != project_ || next->itemId_ != itemId_ ||
            step_ < 0 || next->step_ != step_)
            return false;
        after_ = next->after_;
        return true;
    }

  private:
    Project *project_;
    Project before_, after_;
    int itemId_;
    int step_;
};

} // namespace

void ConsumableEditSession::commit(Project next, int item, int step) {
    if (next.manifest() != project_->manifest())
        undo_->push(new EffectCommand(project_, *project_, std::move(next), item, step));
}

void ConsumableEditSession::remember(int item, const QString &key, const QJsonObject &values,
                                     bool description) {
    const auto source = project_->consumableEffects()->models()[key].toObject();
    if (values == source)
        drafts_.remove(item);
    else
        drafts_[item] = {key, drafts_.contains(item) ? drafts_.value(item).source : source,
                         values, description};
}

void ConsumableEditSession::discard(int item) {
    if (item < 0)
        drafts_.clear();
    else
        drafts_.remove(item);
}

Project ConsumableEditSession::draftCandidate() const {
    auto next = *project_;
    for (const auto &draft : drafts_) {
        const auto current = next.consumableEffects()->models()[draft.key].toObject();
        if (current == draft.values)
            continue;
        if (draft.source != current)
            throw Error("Conflicting original ROM amounts. Review the pending item or shared range.");
        next.editConsumableEffect(draft.key, draft.values, draft.description);
    }
    return next;
}

void ConsumableEditSession::apply(int item) {
    if (item < 0) {
        commit(draftCandidate());
    } else if (drafts_.contains(item)) {
        const auto draft = drafts_.value(item);
        auto next = *project_;
        if (draft.source != next.consumableEffects()->models()[draft.key].toObject())
            throw Error("The saved effect changed. Resolve the pending draft before applying.");
        next.editConsumableEffect(draft.key, draft.values, draft.description);
        commit(std::move(next));
    }
    discard(item);
}

void ConsumableEditSession::restoreAmount(int item, const QString &key, bool description) {
    auto next = *project_;
    next.editConsumableEffect(key, ConsumableEffects::load(project_->rom()).models()[key].toObject(),
                              description);
    commit(std::move(next));
    discard(item);
}

void ConsumableEditSession::restoreTree(int item) {
    auto effects = *project_->consumableEffects();
    const auto loaded = ConsumableEffects::load(project_->rom());
    const auto previousWording = fixedConsumableDescription(effects.tree(item));
    if (loaded.trees().contains(QString::number(item)))
        effects.setTree(item, loaded.tree(item));
    else
        effects.restoreTree(item);
    auto next = *project_;
    next.setConsumableEffects(effects.json());
    if (!previousWording.isEmpty()) {
        next.loadTexts();
        const auto &bank = next.textBanks().constFind("consumables").value();
        if (bank.text(item) == previousWording) {
            if (effects.tree(item) == loaded.tree(item)) {
                const auto original = bank.entries[item].original;
                next.replaceTextBytes("consumables", item, original);
            } else if (!loaded.trees().contains(QString::number(item))) {
                // A shared original-ROM amount may already have been edited in this project.
                const auto retailRule = effects.tree(item).first().toObject();
                const auto wording =
                    fixedConsumableDescription(retailRule["then"].toArray());
                if (!wording.isEmpty())
                    next.setText("consumables", item, wording);
            }
        }
    }
    commit(std::move(next));
}
} // namespace lordly
