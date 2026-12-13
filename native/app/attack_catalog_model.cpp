#include "app/attack_catalog_model.h"
#include "app/attack_effect_assignment.h"
#include "engine/effect_player.h"
namespace lordly {
bool AttackCatalogModel::accepts(int id, Filter filter) const {
    const auto &data = project_.attacks();
    if (!data || id < 1 || id >= data->entries().size() || project_.contentDeleted("attacks", id))
        return false;
    if (filter == All)
        return true;
    const bool resolved = canAssignAttackEffect(project_, id);
    if (filter == SpellArrays)
        return !resolved;
    if (!resolved)
        return false;
    const auto &a = data->entry(id);
    switch (filter) {
    case SpellLinks:
        return u8(a.data, 0) <= 5;
    case EffectDonors:
        return a.visual.frames || a.visual.nativeEffect >= 0 ||
               (u8(a.data, 0) >= 2 && EffectPlayer::retailEffect(a.animation) >= 0);
    case EditedEffects:
        return a.visual.modified();
    default:
        return true;
    }
}
QVector<int> AttackCatalogModel::ids(Filter filter) const {
    QVector<int> result;
    if (project_.attacks())
        for (int id = 1; id < project_.attacks()->entries().size(); ++id)
            if (accepts(id, filter))
                result.append(id);
    return result;
}
} // namespace lordly
