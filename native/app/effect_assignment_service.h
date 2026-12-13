#pragma once
#include "engine/sprite_library.h"
class QUndoStack;
class QWidget;
namespace lordly {
class Project;
// One project undo command, including an independent artwork copy.
int assignComposedEffect(Project *, QUndoStack *, const SpriteAsset &, int attack, bool duplicate);
void chooseEffectAttack(Project *, QUndoStack *, const SpriteAsset &, QWidget *parent);
} // namespace lordly
