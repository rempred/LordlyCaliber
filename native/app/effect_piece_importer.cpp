#include "app/effect_piece_importer.h"
#include "app/effect_composer.h"
#include "app/effect_library_editor.h"
#include "app/effect_piece_list.h"
#include "engine/animation_file_import.h"
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
namespace lordly::EffectPieceImporter {
bool insert(QWidget *parent, EffectComposition &model, SpriteAsset artwork, int start,
            int replaceIndex) {
    artwork.validate();
    artwork.provenance.remove("effectComposition");
    artwork.id = SpriteLibrary::newId();
    const bool replacing = replaceIndex >= 0;
    EffectPiece piece;
    if (replacing) {
        piece = model.pieces.at(replaceIndex);
    } else {
        piece.id = SpriteLibrary::newId();
        piece.name = artwork.name;
        piece.start = start;
        piece.duration = std::min(30, model.duration - start);
        piece.fromScale = piece.toScale =
            std::clamp(96 * 100 / std::max(artwork.size.width(), artwork.size.height()), 1, 100);
    }
    if (artwork.kind == "sequence" || artwork.frames.size() > 1) {
        qint64 ticks = 0;
        for (const auto &frame : artwork.frames)
            ticks += frame.ticks;
        const auto required = (ticks * 100 + piece.speedPercent - 1) / piece.speedPercent;
        const auto available = model.duration - piece.start;
        if (required > available) {
            const qint64 end = piece.start + required;
            const bool possible = end <= EffectComposition::maxTicks &&
                                  end * model.size.width() * model.size.height() <=
                                      EffectComposition::maxRenderedPixels;
            QMessageBox prompt(QMessageBox::Question, "Sequence duration",
                               QString("This sequence needs %1 ticks. Only %2 remain at tick %3.")
                                   .arg(required)
                                   .arg(available)
                                   .arg(piece.start),
                               QMessageBox::NoButton, parent);
            prompt.setObjectName("compositionOverflow");
            auto extend = prompt.addButton("Extend timeline", QMessageBox::AcceptRole);
            auto trim = prompt.addButton("Trim", QMessageBox::ActionRole);
            auto cancel = prompt.addButton(QMessageBox::Cancel);
            prompt.setDefaultButton(cancel);
            prompt.setEscapeButton(cancel);
            extend->setEnabled(possible);
            prompt.setInformativeText(
                possible ? QString("Extend to %1 ticks or trim playback to the remaining time. "
                                   "Source frames are retained.")
                               .arg(end)
                         : QString("Extending to %1 ticks would exceed the duration or pixel "
                                   "limit. Trim keeps the source frames.")
                               .arg(end));
            prompt.exec();
            if (prompt.clickedButton() == extend && possible) {
                model.duration = int(end);
                piece.duration = int(required);
            } else if (prompt.clickedButton() == trim)
                piece.duration = available;
            else
                return false;
        } else if (!replacing)
            piece.duration = int(required);
    }
    piece.artwork = std::move(artwork);
    if (replacing)
        model.pieces[replaceIndex] = std::move(piece);
    else
        model.pieces.append(std::move(piece));
    return true;
}
} // namespace lordly::EffectPieceImporter

namespace lordly {
void EffectComposer::importPiece(SpriteAsset artwork) {
    if (replacing_)
        replacePiece(pieces_->selectedIndex(model_), std::move(artwork));
    else
        addPiece(std::move(artwork));
}
void EffectComposer::chooseEffect() {
    QDialog dialog(this);
    dialog.setWindowTitle("Choose a piece from an effect");
    dialog.resize(1080, 720);
    auto layout = new QVBoxLayout(&dialog);
    QUndoStack scratch;
    auto browser = new EffectLibraryEditor(project_, &scratch, [] {}, &dialog, true);
    layout->addWidget(browser);
    connect(browser, &EffectLibraryEditor::pieceChosen, &dialog,
            [this, &dialog](const SpriteAsset &piece) {
                guarded([&] {
                    importPiece(piece);
                    dialog.accept();
                });
            });
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    dialog.exec();
}
void EffectComposer::chooseLibrary() {
    QStringList labels, ids;
    for (const auto &a : project_->sprites().assets()) {
        labels << QString("%1 · %2").arg(labels.size() + 1).arg(a.name);
        ids << a.id;
    }
    if (ids.isEmpty())
        throw Error("The Art Library is empty. Add a piece from game effects or files.");
    bool ok = false;
    const auto name =
        QInputDialog::getItem(this, "Choose library artwork", "Artwork", labels, 0, false, &ok);
    if (ok)
        importPiece(project_->sprites().asset(ids[labels.indexOf(name)]));
}
void EffectComposer::chooseFile() {
    const auto paths = QFileDialog::getOpenFileNames(
        this, "Choose effect artwork", {}, "Artwork and sequences (*.png *.zip *.json *.lcsprite)");
    if (!paths.isEmpty())
        importPiece(importAnimationFiles(paths));
}
} // namespace lordly
