#include "app/attack_targeting_presenter.h"
#include "engine/attack_data.h"
namespace lordly {
int AttackTargetingPresenter::mask(const Attack &a, int originalPattern) {
    if (AttackData::isTemplate(a.behavior))
        return 0;
    int mask = a.targetPattern == 12 ? a.targetMask
               : a.targetPattern == 2 || a.targetPattern == 10 || a.targetPattern == 11 ? 511
               : a.targetPattern >= 3 && a.targetPattern <= 5 ? 7 << ((a.targetPattern - 3) * 3)
               : a.targetPattern == 6                         ? 146
               : a.targetPattern == 7                         ? 56
               : a.targetPattern == 8                         ? 186
                                                              : 16;
    if (!a.targetPattern && !a.targetSide)
        mask = originalPattern == 1 || originalPattern == 8                            ? 16
               : originalPattern >= 2 && originalPattern <= 4                          ? 186
               : originalPattern == 5 || originalPattern == 6 || originalPattern == 11 ? 511
               : originalPattern == 7                                                  ? 186
               : originalPattern == 9 || originalPattern == 10                         ? 511
               : originalPattern == 12                                                 ? 146
               : originalPattern == 14                                                 ? 16
                                                                                       : 0;

    return mask;
}
AttackTargetingPresenter AttackTargetingPresenter::sample(const Rom &rom, const Attack &a,
                                                          int caster, int fixedCell) {
    AttackTargetingPresenter sample;
    sample.caster = caster;
    sample.allies = effectTargetsAllies(a);
    const int pattern = retailTargetPattern(rom, a);
    sample.effectiveMask = mask(a, pattern);
    sample.strikeMode = usesRetailSixStrikes(a, pattern) ? RetailSix
                        : a.targetPattern == 11          ? Repeated
                                                         : Group;
    if (a.targetPattern == 9 || a.targetSide == 3) {
        fixedCell = 0;
        sample.effectiveMask = 1;
    } else if (a.targetPattern == 1 || (!a.targetPattern && a.targetSide)) {
        // The rule diagram is centered. The single-actor fixture occupies the first slot.
        sample.occupiedPositions << 0;
        return sample;
    }
    if (fixedCell >= 0) {
        sample.selectedTarget = fixedCell;
        sample.occupiedPositions << fixedCell;
    } else if (!a.targetPattern) {
        // Retail choreography uses five actors even when the gameplay pattern is narrower.
        sample.occupiedPositions = {0, 1, 2, 3, 4};
    } else {
        // The visual player can supply at most five actors. Empty cells outside this
        // fixture can still be eligible in battle.
        for (int cell = 0; cell < 9 && sample.occupiedPositions.size() < 5; ++cell)
            if (sample.effectiveMask & (1 << cell))
                sample.occupiedPositions << cell;
        if (sample.occupiedPositions.isEmpty())
            sample.occupiedPositions << 4;
        if (!sample.occupiedPositions.contains(sample.selectedTarget))
            sample.selectedTarget = sample.occupiedPositions.first();
    }
    return sample;
}
EffectPlayer::Scene AttackTargetingPresenter::scene(const Attack &a, bool enemy) const {
    EffectPlayer::Scene scene;
    scene.sourceClass = caster;
    scene.enemyCaster = enemy;
    scene.allies = allies;
    scene.targetCount = occupiedPositions.size();
    scene.targetCells = occupiedPositions;
    scene.strikeCount = strikeMode == Repeated ? a.strikeCount : 0;
    scene.retailSixStrikes = strikeMode == RetailSix;
    scene.attack = a.animation;
    return scene;
}
QString AttackTargetingPresenter::description() const {
    QStringList cells, eligible;
    for (int cell : occupiedPositions)
        cells << QString::number(cell + 1);
    for (int i = 0; i < 9; ++i)
        if (effectiveMask & (1 << i))
            eligible << QString::number(i + 1);
    return QString("Sample formation · %1 · %2 in cells %3. "
                   "Gameplay eligibility for target %4 includes %5. Placement follows the effect.")
        .arg(allies ? "Allies" : "Opponents")
        .arg(cells.size() == 1 ? "1 visual target" : QString("%1 visual targets").arg(cells.size()))
        .arg(cells.join(", "))
        .arg(selectedTarget + 1)
        .arg(eligible.isEmpty() ? "none" : eligible.join(", "));
}
} // namespace lordly
