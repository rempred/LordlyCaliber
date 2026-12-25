#pragma once

class QWidget;

namespace lordly {
class Project;
class RecordModel;

bool showRenameClassDialog(QWidget *parent, const Project &project, RecordModel &model, int id);
int showNewClassDialog(QWidget *parent, RecordModel &model);
int showCopyClassDialog(QWidget *parent, const Project &project, RecordModel &model, int sourceId);
bool showRenameItemDialog(QWidget *parent, const Project &project, RecordModel &model, int id);
int showNewItemDialog(QWidget *parent, RecordModel &model);
int showCopyItemDialog(QWidget *parent, const Project &project, RecordModel &model, int sourceId);
int showCreateWeaponTypeDialog(QWidget *parent, RecordModel &model, int itemId);
bool showRenameConsumableDialog(QWidget *parent, Project &project, RecordModel &model, int id);
int showNewConsumableDialog(QWidget *parent, RecordModel &model);
int showCopyConsumableDialog(QWidget *parent, const Project &project, RecordModel &model, int sourceId);
} // namespace lordly
