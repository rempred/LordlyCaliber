#pragma once
#include "engine/effect_composition.h"
class QWidget;
namespace lordly::EffectPieceImporter {
// A canceled import leaves the caller's draft and history intact.
bool insert(QWidget *, EffectComposition &, SpriteAsset, int start, int replaceIndex = -1);
} // namespace lordly::EffectPieceImporter
