#include "app/effect_piece_inspector.h"
#include "app/attack_controls.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QTabWidget>
#include <QVBoxLayout>
namespace lordly {
using namespace attack_controls;
EffectPieceInspector::EffectPieceInspector(std::function<void(PieceEdit)> edit)
    : editPiece(std::move(edit)) {
    auto pieceLayout = new QVBoxLayout(this);
    auto titleForm = new QFormLayout;
    pieceLayout->addLayout(titleForm);
    auto tabs = new QTabWidget;
    tabs->setObjectName("compositionPieceTabs");
    pieceLayout->addWidget(tabs);
    auto page = [&](const QString &label) {
        auto widget = new QWidget;
        auto form = new QFormLayout(widget);
        tabs->addTab(widget, label);
        return form;
    };
    auto timingForm = page("Timing"), movementForm = page("Movement"),
         appearanceForm = page("Appearance");
    auto form = timingForm;
    pieceLayout->addStretch();
    pieceName_ = new QLineEdit;
    pieceName_->setMaxLength(120);
    pieceName_->setObjectName("compositionPieceName");
    titleForm->addRow("Selected piece", pieceName_);
    connect(pieceName_, &QLineEdit::editingFinished, this, [this] {
        editPiece([this](EffectPiece &p) { p.name = pieceName_->text().trimmed(); });
    });
    auto value = [this, &form](const QString &label, const char *id, int lo, int hi,
                               int EffectPiece::*member, const QString &suffix = {}) {
        auto s = spin(id, lo, hi, suffix);
        form->addRow(label, s);
        connect(s, &QSpinBox::valueChanged, this, [this, member](int n) {
            editPiece([member, n](EffectPiece &p) { p.*member = n; });
        });
        return s;
    };
    start_ = value("Appears at", "compositionStart", 0, 299, &EffectPiece::start, " ticks");
    duration_ =
        value("Visible for", "compositionVisible", 1, 300, &EffectPiece::duration, " ticks");
    speed_ = value("Artwork speed", "compositionSpeed", 25, 400, &EffectPiece::speedPercent, "%");
    auto timingHelp =
        new QLabel("100% = original speed; 50% = half speed; 200% = double speed. "
                   "Movement still takes the full Visible for time. 30 ticks = 1 second.");
    timingHelp->setWordWrap(true);
    timingForm->addRow(timingHelp);
    form = movementForm;
    auto position = [this, form](const QString &label, bool end) {
        auto row = new QHBoxLayout;
        auto x = spin(end ? "compositionToX" : "compositionFromX", -512, 512);
        auto y = spin(end ? "compositionToY" : "compositionFromY", -512, 512);
        row->addWidget(new QLabel("X"));
        row->addWidget(x);
        row->addWidget(new QLabel("Y"));
        row->addWidget(y);
        form->addRow(label, row);
        connect(x, &QSpinBox::valueChanged, this, [this, end](int n) {
            editPiece([end, n](EffectPiece &p) {
                if (!end && p.from == p.to)
                    p.to.setX(n);
                (end ? p.to : p.from).setX(n);
            });
        });
        connect(y, &QSpinBox::valueChanged, this, [this, end](int n) {
            editPiece([end, n](EffectPiece &p) {
                if (!end && p.from == p.to)
                    p.to.setY(n);
                (end ? p.to : p.from).setY(n);
            });
        });
        if (end) {
            toX_ = x;
            toY_ = y;
        } else {
            fromX_ = x;
            fromY_ = y;
        }
    };
    position("Start position", false);
    position("End position", true);
    form = appearanceForm;
    fromScale_ = value("Start size", "compositionFromScale", 1, 400, &EffectPiece::fromScale, "%");
    toScale_ = value("End size", "compositionToScale", 1, 400, &EffectPiece::toScale, "%");
    fromAngle_ =
        value("Start rotation", "compositionFromAngle", -1080, 1080, &EffectPiece::fromAngle, "°");
    toAngle_ = value("End rotation", "compositionToAngle", -1080, 1080, &EffectPiece::toAngle, "°");
    fromOpacity_ =
        value("Start opacity", "compositionFromOpacity", 0, 100, &EffectPiece::fromOpacity, "%");
    toOpacity_ = value("End opacity", "compositionToOpacity", 0, 100, &EffectPiece::toOpacity, "%");
    easing_ = new QComboBox;
    easing_->setObjectName("compositionEasing");
    easing_->addItems(
        {"Constant speed", "Start slowly", "Finish slowly", "Start and finish slowly"});
    movementForm->addRow("Motion curve", easing_);
    connect(easing_, &QComboBox::currentIndexChanged, this,
            [this](int n) { editPiece([n](EffectPiece &p) { p.easing = n; }); });
    loop_ = new QCheckBox("Repeat artwork frames");
    timingForm->addRow(loop_);
    connect(loop_, &QCheckBox::toggled, this,
            [this](bool b) { editPiece([b](EffectPiece &p) { p.loop = b; }); });
    auto coordinates = new QLabel(
        "X = 0, Y = 0 is the centre. Positive X moves right; positive Y moves down. "
        "Each piece has its own timeline. Size, rotation and opacity change from Start to End.");
    coordinates->setWordWrap(true);
    movementForm->addRow(coordinates);
}
void EffectPieceInspector::display(const EffectPiece &p) {
    pieceName_->setText(p.name);
    start_->setValue(p.start);
    duration_->setValue(p.duration);
    speed_->setValue(p.speedPercent);
    speed_->setEnabled(p.artwork.frames.size() > 1);
    fromX_->setValue(p.from.x());
    fromY_->setValue(p.from.y());
    toX_->setValue(p.to.x());
    toY_->setValue(p.to.y());
    fromScale_->setValue(p.fromScale);
    toScale_->setValue(p.toScale);
    fromAngle_->setValue(p.fromAngle);
    toAngle_->setValue(p.toAngle);
    fromOpacity_->setValue(p.fromOpacity);
    toOpacity_->setValue(p.toOpacity);
    easing_->setCurrentIndex(p.easing);
    loop_->setChecked(p.loop);
    loop_->setVisible(p.artwork.frames.size() > 1);
    for (auto control : {toX_, toY_, toScale_, toAngle_, toOpacity_})
        control->setEnabled(p.duration > 1);
    easing_->setEnabled(p.duration > 1);
}
} // namespace lordly
