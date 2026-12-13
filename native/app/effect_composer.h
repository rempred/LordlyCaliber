#pragma once
#include "app/effect_assignment_service.h"
#include "app/effect_composition_session.h"
#include "engine/project.h"
#include <QDialog>
#include <QElapsedTimer>
class QLineEdit;
class QSpinBox;
class QComboBox;
class QCheckBox;
class QLabel;
class QPushButton;
class QSlider;
namespace lordly {
class EffectCanvas;
class EffectPieceList;
class EffectPieceInspector;
class EffectComposer : public QDialog {
    Q_OBJECT
  public:
    EffectComposer(Project *, EffectComposition, QWidget * = nullptr, bool allowAssign = false);
    ~EffectComposer() override;
    const EffectComposition &composition() const {
        return model_;
    }
    SpriteAsset asset() const {
        return model_.bake();
    }
    bool addPiece(SpriteAsset);
    void replacePiece(int index, SpriteAsset);
    void setComposition(const EffectComposition &);
    bool assignAfterSave() const {
        return assignAfter_;
    }

  protected:
    void keyPressEvent(QKeyEvent *) override;

  private:
    void record(EffectComposition);
    void history(int);
    void refresh();
    void updatePreview();
    void editPiece(const std::function<void(EffectPiece &)> &);
    void chooseLibrary();
    void chooseEffect();
    void chooseFile();
    void importPiece(SpriteAsset);
    void guarded(const std::function<void()> &);
    void finish(bool assign);
    Project *project_;
    EffectCompositionSession session_;
    const EffectComposition &model_;
    bool refreshing_ = false, playing_ = false, editEnd_ = false, assignAfter_ = false;
    bool replacing_ = false;
    int playFrom_ = 0;
    QElapsedTimer clock_;
    EffectCanvas *canvas_;
    EffectPieceList *pieces_;
    QLineEdit *name_;
    QSpinBox *width_, *height_, *length_;
    QComboBox *placement_;
    QCheckBox *playbackLoop_, *showOtherPieces_ = nullptr;
    EffectPieceInspector *inspector_;
    QLabel *budget_;
    QPushButton *play_, *undo_, *redo_;
    QPushButton *placeStartBtn_ = nullptr, *placeEndBtn_ = nullptr, *alignBtn_ = nullptr;
    QSlider *time_;
    QLabel *timeLabel_, *notice_;
};
} // namespace lordly
