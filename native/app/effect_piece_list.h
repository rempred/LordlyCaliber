#pragma once
#include "engine/effect_composition.h"
#include <QListWidget>
namespace lordly {
class EffectPieceList final : public QListWidget {
  public:
    EffectPieceList();
    void sync(const EffectComposition &);
    int selectedIndex(const EffectComposition &) const;
    QString selectedId() const;
    void selectId(const QString &);
};
} // namespace lordly
