#include "app/effect_composition_session.h"
namespace lordly {
EffectCompositionSession::EffectCompositionSession(EffectComposition initial)
    : model_(std::move(initial)) {
    model_.validate();
    history_.append(model_);
}
bool EffectCompositionSession::record(EffectComposition next) {
    if (next == model_)
        return false;
    next.validate();
    history_.resize(at_ + 1);
    history_.append(next);
    ++at_;
    model_ = std::move(next);
    return true;
}
bool EffectCompositionSession::move(int delta) {
    if (at_ + delta < 0 || at_ + delta >= history_.size())
        return false;
    at_ += delta;
    model_ = history_[at_];
    return true;
}
} // namespace lordly
