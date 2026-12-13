#pragma once
#include "app/effect_piece_inspector.h"
class QMenu;
namespace lordly::EffectAlignmentController {
void populate(QMenu *, const EffectComposition &, int selected, std::function<void(PieceEdit)>);
}
