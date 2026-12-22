#pragma once
#include <QWidget>

namespace lordly {
class SaveEditor;

QWidget *createSaveSoldiersTab(SaveEditor *editor);
QWidget *createSaveFlagsTab(SaveEditor *editor);
QWidget *createSaveWorldMapTab(SaveEditor *editor);
QWidget *createSaveOptionsTab(SaveEditor *editor);
QWidget *createSaveSuspendTab(SaveEditor *editor);
} // namespace lordly
