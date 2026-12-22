#pragma once
#include "engine/animation_overrides.h"
#include "rebuild/compiler.h"
namespace lordly {
QByteArray compileBattleCommand(const Compiler &, const QString &, bool high, bool overrides);
QByteArray rebuildAnimationOverrides(const Rom &, const AnimationOverrides &, const ClassData &,
                                     const Compiler &, const QString &directory,
                                     bool shiftedBattle = false);
}
