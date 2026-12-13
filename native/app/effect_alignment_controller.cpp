#include "app/effect_alignment_controller.h"
#include <QMenu>
namespace lordly::EffectAlignmentController {
void populate(QMenu *alignMenu, const EffectComposition &model, int cur,
              std::function<void(PieceEdit)> editPiece) {
    alignMenu->clear();
    if (cur < 0 || cur >= model.pieces.size())
        return;
    alignMenu->addAction("Reset Start && End to centre (0, 0)", alignMenu, [editPiece] {
        editPiece([](EffectPiece &p) { p.from = p.to = QPoint(0, 0); });
    });
    if (model.pieces[cur].duration > 1) {
        alignMenu->addAction("Match End to Start", alignMenu,
                             [editPiece] { editPiece([](EffectPiece &p) { p.to = p.from; }); });
        alignMenu->addAction("Match Start to End", alignMenu,
                             [editPiece] { editPiece([](EffectPiece &p) { p.from = p.to; }); });
    }
    bool addedSep = false;
    for (int i = int(model.pieces.size()) - 1; i >= 0; --i) {
        if (i == cur)
            continue;
        if (!addedSep) {
            alignMenu->addSeparator();
            addedSep = true;
        }
        const auto other = model.pieces[i];
        const QString label = other.name.section("·", 0, 0).trimmed().isEmpty()
                                  ? QString("Piece %1").arg(i + 1)
                                  : other.name.section("·", 0, 0).trimmed();
        alignMenu->addAction(QString("Match %1's Start && End (%2, %3) → (%4, %5)")
                                 .arg(label)
                                 .arg(other.from.x())
                                 .arg(other.from.y())
                                 .arg(other.to.x())
                                 .arg(other.to.y()),
                             alignMenu, [editPiece, other] {
                                 editPiece([other](EffectPiece &p) {
                                     p.from = other.from;
                                     p.to = p.duration > 1 ? other.to : other.from;
                                 });
                             });
        alignMenu->addAction(QString("Place Start at %1's Start (%2, %3)")
                                 .arg(label)
                                 .arg(other.from.x())
                                 .arg(other.from.y()),
                             alignMenu, [editPiece, other] {
                                 editPiece([other](EffectPiece &p) {
                                     if (p.from == p.to)
                                         p.to = other.from;
                                     p.from = other.from;
                                 });
                             });
        if (other.from != other.to) {
            alignMenu->addAction(QString("Place Start at %1's End (%2, %3)")
                                     .arg(label)
                                     .arg(other.to.x())
                                     .arg(other.to.y()),
                                 alignMenu, [editPiece, other] {
                                     editPiece([other](EffectPiece &p) {
                                         if (p.from == p.to)
                                             p.to = other.to;
                                         p.from = other.to;
                                     });
                                 });
        }
        if (model.pieces[cur].duration > 1) {
            alignMenu->addAction(QString("Place End at %1's End (%2, %3)")
                                     .arg(label)
                                     .arg(other.to.x())
                                     .arg(other.to.y()),
                                 alignMenu, [editPiece, other] {
                                     editPiece([other](EffectPiece &p) { p.to = other.to; });
                                 });
            if (other.from != other.to) {
                alignMenu->addAction(QString("Place End at %1's Start (%2, %3)")
                                         .arg(label)
                                         .arg(other.from.x())
                                         .arg(other.from.y()),
                                     alignMenu, [editPiece, other] {
                                         editPiece([other](EffectPiece &p) { p.to = other.from; });
                                     });
            }
        }
    }
}
} // namespace lordly::EffectAlignmentController
