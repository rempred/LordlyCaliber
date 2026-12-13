#pragma once
#include "app/effect_artwork.h"
#include "engine/project.h"
#include <QWidget>
class QListWidget;
class QLineEdit;
class QLabel;
class QPushButton;
class QUndoStack;
class QCheckBox;
namespace lordly {
class EffectPreviewWidget;
class EffectLibraryEditor : public QWidget {
    Q_OBJECT
  public:
    EffectLibraryEditor(Project *, QUndoStack *, std::function<void()> changed, QWidget * = nullptr,
                        bool picker = false);
    void selectEffect(int);
    QListWidget *catalog() const { return sources_; }
    void selectAttack(int);
    void selectSavedEffect(const QString &);
    SpriteAsset selectedPiece() const;
    QString saveArtwork(const QString &name = {});
    void exportArtwork(const QString &) const;
    bool exportSequence(const QString &, EffectExport);
  signals:
    void editArtwork(const QString &id);
    void pieceChosen(const SpriteAsset &);

  protected:
    void showEvent(QShowEvent *) override;

  private:
    void refreshSources();
    void compose(bool fromPiece, bool editSaved = false);
    void loadSelection();
    void filter();
    void refreshPiece();
    void populateArtwork();
    void clearArtwork();
    QImage selectedImage() const;
    void guarded(const std::function<void()> &);
    Project *project_;
    QUndoStack *undo_;
    QLineEdit *search_;
    QListWidget *sources_, *pieces_;
    EffectPreviewWidget *stage_;
    QLabel *piecePreview_, *details_, *notice_;
    QPushButton *save_, *export_, *edit_;
    QString sourceName_, savedId_;
    QPushButton *editEffect_, *renameEffect_, *assignEffect_, *moreEffect_;
    bool picker_ = false;
    int requested_ = -1;
    AttackVisual visual_;
    std::optional<SpriteAsset> rendered_;
    QMap<quint32, QImage> images_;
};
} // namespace lordly
