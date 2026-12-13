#pragma once
#include <QVector>
namespace lordly {
class Project;
class AttackCatalogModel {
  public:
    enum Filter {
        All,
        Resolved,
        SpellArrays,
        SpellLinks,
        EffectDonors,
        EditedEffects,
        EditableCaptions
    };
    explicit AttackCatalogModel(const Project &project) : project_(project) {}
    bool accepts(int id, Filter) const;
    QVector<int> ids(Filter) const;

  private:
    const Project &project_;
};
} // namespace lordly
