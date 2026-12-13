#pragma once
#include "engine/effect_composition.h"
namespace lordly {
class EffectCompositionSession {
  public:
    explicit EffectCompositionSession(EffectComposition);
    const EffectComposition &current() const {
        return model_;
    }
    bool record(EffectComposition);
    bool move(int delta);
    bool canUndo() const {
        return at_ > 0;
    }
    bool canRedo() const {
        return at_ + 1 < history_.size();
    }

  private:
    EffectComposition model_;
    QVector<EffectComposition> history_;
    int at_ = 0;
};
} // namespace lordly
