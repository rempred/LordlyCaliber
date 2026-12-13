#pragma once
#include "engine/effect_composition.h"
#include <QWidget>
#include <functional>
class QSpinBox;
class QComboBox;
class QLineEdit;
class QCheckBox;
namespace lordly {
using PieceEdit = std::function<void(EffectPiece &)>;
class EffectPieceInspector final : public QWidget {
  public:
    explicit EffectPieceInspector(std::function<void(PieceEdit)>);
    void display(const EffectPiece &);

  private:
    std::function<void(PieceEdit)> editPiece;
    QLineEdit *pieceName_;
    QSpinBox *start_, *duration_, *speed_, *fromX_, *fromY_, *toX_, *toY_;
    QSpinBox *fromScale_, *toScale_, *fromAngle_, *toAngle_, *fromOpacity_, *toOpacity_;
    QComboBox *easing_;
    QCheckBox *loop_;
};
} // namespace lordly
