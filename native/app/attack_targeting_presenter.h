#pragma once
#include "app/effect_artwork.h"

namespace lordly {
struct AttackTargetingPresenter {
    enum StrikeMode { Group, Repeated, RetailSix };
    int caster = 0;
    bool allies = false;
    QVector<int> occupiedPositions;
    int selectedTarget = 4, effectiveMask = 0;
    StrikeMode strikeMode = Group;
    static int mask(const Attack &, int originalPattern);
    static AttackTargetingPresenter sample(const Rom &, const Attack &, int caster,
                                           int fixedCell = -1);
    EffectPlayer::Scene scene(const Attack &, bool enemy) const;
    QString description() const;
};
} // namespace lordly
