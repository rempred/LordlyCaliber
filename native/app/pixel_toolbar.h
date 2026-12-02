#pragma once
#include "app/sprite_editor.h"
#include <QWidget>
#include <functional>

class QComboBox;
class QSpinBox;
class QCheckBox;
class QPushButton;
class QListWidget;
class QLineEdit;
class QHBoxLayout;
class QButtonGroup;

namespace lordly {

class PixelToolbar : public QWidget {
    Q_OBJECT
  public:
    PixelToolbar(SpriteCanvas *canvas, const QString &toolComboName, int initialZoom,
                 int maxZoom = 32, const QString &zoomSpinName = {}, QWidget *parent = nullptr);
    QComboBox *toolCombo() const { return tool_; }
    QSpinBox *brushSpin() const { return brush_; }
    QSpinBox *zoomSpin() const { return zoom_; }
    QCheckBox *gridCheck() const { return grid_; }
    QHBoxLayout *leadingLayout() const { return leading_; }

  private:
    SpriteCanvas *canvas_;
    QHBoxLayout *leading_;
    QComboBox *tool_;
    QButtonGroup *pills_;
    QSpinBox *brush_;
    QSpinBox *zoom_;
    QCheckBox *grid_;
};

class ProjectLibraryDrawer : public QWidget {
    Q_OBJECT
  public:
    ProjectLibraryDrawer(Project *project, QUndoStack *undo, std::function<void()> saveCurrent,
                         std::function<void(const QImage &)> applyImage, QWidget *parent = nullptr);
    void refresh();

  private:
    Project *project_;
    std::function<void()> saveCurrent_;
    std::function<void(const QImage &)> applyImage_;
    QLineEdit *search_;
    QListWidget *assets_;
    QSpinBox *frame_;
    QPushButton *apply_;
};

} // namespace lordly
