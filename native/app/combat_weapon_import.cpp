#include "app/combat_weapon_import.h"
#include "engine/animation_file_import.h"
#include "engine/pose_preview.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace lordly {
namespace {
struct Source {
    QStringList files;
    QVector<int> items;
};
QString filesLabel(const QStringList &files) {
    const auto first = QFileInfo(files.first()).fileName();
    return files.size() == 1 ? first : QString("%1 and %2 more").arg(first).arg(files.size() - 1);
}
QString indexPath(const QDir &root, const QJsonValue &value) {
    const QString relative = value.toString();
    if (relative.isEmpty() || !QDir::isRelativePath(relative))
        throw Error("Use a relative artwork path in the index");
    const auto path = QFileInfo(root.filePath(relative)).canonicalFilePath();
    const auto rel = root.relativeFilePath(path);
    if (path.isEmpty() || !QFileInfo(path).isFile() || rel == ".." || rel.startsWith("../") ||
        !QDir::isRelativePath(rel))
        throw Error("Missing artwork or path outside the class directory: " + relative);
    return path;
}
} // namespace
std::optional<Project> chooseCombatWeaponLayers(Project base, CombatAnimationTarget target,
                                                QWidget *parent) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Import weapon layers");
    dialog.setObjectName("combatWeaponImport");
    auto layout = new QVBoxLayout(&dialog);
    auto description = new QLabel(
        QString("%1 · %2 · %3\nEach item selects a weapon drawing for this pose. Items sharing an "
                "appearance slot share its artwork.")
            .arg(base.record(Table::Classes, target.classId).name,
                 combatAnimationName(base, target), target.flags & 1 ? "Enemy" : "Player"));
    description->setWordWrap(true);
    layout->addWidget(description);
    const auto entry = base.animationRoutes()->entry(target.classId);
    if (entry.equipmentArt >= 0) {
        auto note = new QLabel("Applying will switch this class's equipment artwork from a fixed "
                               "item to the equipped item for every pose.");
        note->setWordWrap(true);
        layout->addWidget(note);
    }
    QVector<Source> weapons;
    QStringList body;
    auto form = new QFormLayout;
    auto bodyRow = new QHBoxLayout;
    QLabel bodyName("Keep current pose and timing");
    QPushButton pickBody("Choose body…"), clearBody("Use current pose");
    pickBody.setObjectName("weaponLayerBodyFiles");
    bodyRow->addWidget(&bodyName, 1);
    bodyRow->addWidget(&pickBody);
    bodyRow->addWidget(&clearBody);
    form->addRow("Body", bodyRow);
    QComboBox items;
    items.setObjectName("weaponLayerItem");
    const auto variants = base.animationRoutes()->section(2);
    for (const auto &r : base.records(Table::Items))
        if (r.id > 0 && r.id < variants.size() && !base.contentDeleted("items", r.id) &&
            WeaponTypes::isWeapon(u8(r.bytes, ItemData::equipmentTypeOffset)) &&
            u8(variants, r.id) != 255)
            items.addItem(QString("%1 · %2 (slot %3)")
                              .arg(r.id)
                              .arg(r.name.simplified())
                              .arg(u8(variants, r.id)),
                          r.id);
    QPushButton pickWeapon("Assign weapon files…");
    pickWeapon.setObjectName("weaponLayerFiles");
    auto equipment = new QHBoxLayout;
    equipment->addWidget(&items, 1);
    equipment->addWidget(&pickWeapon);
    form->addRow("Equipped item", equipment);
    layout->addLayout(form);
    QListWidget list;
    list.setObjectName("weaponLayerTracks");
    layout->addWidget(&list);
    QLabel fallback("Applying replaces this pose's weapon set. Slot 0 supplies the fallback "
                    "drawing. Leave slot 0 empty for a transparent fallback.");
    fallback.setWordWrap(true);
    layout->addWidget(&fallback);
    QPushButton remove("Remove selected track"), index("Open class animation index…");
    index.setObjectName("weaponLayerIndex");
    auto actions = new QHBoxLayout;
    actions->addWidget(&remove);
    actions->addStretch();
    actions->addWidget(&index);
    layout->addLayout(actions);
    QCheckBox loop("Loop imported body"), behind("Draw weapon behind the body"),
        anchor("Override file anchors");
    loop.setChecked(target.action == -1 || target.action == -2);
    loop.setEnabled(false);
    QSpinBox x, y, fps;
    for (auto *v : {&x, &y}) {
        v->setRange(-32767, 32767);
        v->setEnabled(false);
    }
    fps.setRange(1, 60);
    fps.setValue(15);
    auto positions = new QHBoxLayout;
    positions->addWidget(&anchor);
    positions->addWidget(new QLabel("X"));
    positions->addWidget(&x);
    positions->addWidget(new QLabel("Y"));
    positions->addWidget(&y);
    positions->addWidget(new QLabel("Loose PNGs (fps)"));
    positions->addWidget(&fps);
    layout->addLayout(positions);
    layout->addWidget(&loop);
    layout->addWidget(&behind);
    QObject::connect(&anchor, &QCheckBox::toggled, &dialog, [&](bool on) {
        x.setEnabled(on);
        y.setEnabled(on);
    });
    QLabel message;
    message.setWordWrap(true);
    message.setObjectName("weaponLayerStatus");
    layout->addWidget(&message);
    auto chooseFiles = [&](const QString &title) {
        return QFileDialog::getOpenFileNames(
            &dialog, title, {}, "Animation tracks (*.zip *.png *.lcsprite);;All files (*)");
    };
    auto refresh = [&] {
        bodyName.setText(body.isEmpty() ? "Keep current pose and timing" : filesLabel(body));
        bodyName.setToolTip(body.join("\n"));
        clearBody.setEnabled(!body.isEmpty());
        loop.setEnabled(!body.isEmpty());
        list.clear();
        for (const auto &s : weapons) {
            QStringList names;
            for (int item : s.items)
                names << base.record(Table::Items, item).name.simplified();
            list.addItem(names.join(", ") + " — " + filesLabel(s.files));
            list.item(list.count() - 1)->setToolTip(s.files.join("\n"));
        }
        if (!weapons.isEmpty())
            list.setCurrentRow(weapons.size() - 1);
        remove.setEnabled(!weapons.isEmpty());
        message.clear();
    };
    QObject::connect(&pickBody, &QPushButton::clicked, &dialog, [&] {
        auto files = chooseFiles("Body sequence or PNG frames");
        if (!files.isEmpty()) {
            body = files;
            refresh();
        }
    });
    QObject::connect(&clearBody, &QPushButton::clicked, &dialog, [&] {
        body.clear();
        refresh();
    });
    QObject::connect(&pickWeapon, &QPushButton::clicked, &dialog, [&] {
        if (items.currentIndex() < 0)
            return;
        auto files = chooseFiles("Weapon sequence or transparent PNG frames");
        if (files.isEmpty())
            return;
        const int item = items.currentData().toInt();
        for (auto &source : weapons) {
            if (source.files != files)
                continue;
            if (!source.items.contains(item))
                source.items << item;
            refresh();
            return;
        }
        weapons << Source{files, {item}};
        refresh();
    });
    QObject::connect(&remove, &QPushButton::clicked, &dialog, [&] {
        if (list.currentRow() >= 0) {
            weapons.removeAt(list.currentRow());
            refresh();
        }
    });
    QObject::connect(&index, &QPushButton::clicked, &dialog, [&] {
        const auto path =
            QFileDialog::getOpenFileName(&dialog, "Class animation index", {}, "JSON (*.json)");
        if (path.isEmpty())
            return;
        try {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly) || file.size() > 2 * 1024 * 1024)
                throw Error("Cannot read class animation index");
            const auto meta = QJsonDocument::fromJson(file.readAll()).object();
            if (meta["format"] != "lordly-class-animations" || meta["version"] != 1)
                throw Error("Expected lordly-class-animations version 1");
            const auto root = QFileInfo(path).absoluteDir();
            const bool motion = target.action < 0;
            const int actionId = motion ? combatMotions().value(target.action) : target.action;
            QVector<QJsonObject> matches;
            for (const auto &v : meta["sequences"].toArray()) {
                const auto r = v.toObject();
                if (r[motion ? "motion" : "attack"].toInt(-1) == actionId &&
                    r["side"] == (target.flags & 1 ? "enemy" : "player") &&
                    r["blocked"].toBool() == target.blocked)
                    matches << r;
            }
            if (matches.size() != 1)
                throw Error("The index must contain exactly one entry for the selected animation, "
                            "side and mode");
            const auto r = matches.first();
            QStringList nextBody;
            if (r.contains("body"))
                nextBody << indexPath(root, r["body"]);
            QVector<Source> next;
            for (const auto &v : r["weapons"].toArray()) {
                const auto w = v.toObject();
                Source source{{indexPath(root, w["path"])}, {}};
                for (const auto &item : w["items"].toArray()) {
                    const int itemId = item.toInt(-1);
                    if (items.findData(itemId) < 0)
                        throw Error("Index references an unavailable weapon item");
                    source.items << itemId;
                }
                if (source.items.isEmpty())
                    throw Error("Each weapon track needs item IDs");
                next << source;
            }
            if (next.isEmpty())
                throw Error("No weapon tracks in the selected entry");
            body = nextBody;
            weapons = next;
            loop.setChecked(r["loop"].toBool());
            behind.setChecked(r["behind"].toBool());
            anchor.setChecked(false);
            refresh();
        } catch (const std::exception &e) {
            message.setText(QString::fromUtf8(e.what()));
        }
    });
    refresh();
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons.button(QDialogButtonBox::Ok)->setText("Apply layers");
    auto preview = buttons.addButton("Preview equipped item", QDialogButtonBox::ActionRole);
    QLabel picture;
    picture.setAlignment(Qt::AlignCenter);
    layout->addWidget(&picture);
    layout->addWidget(&buttons);
    std::optional<Project> result;
    auto apply = [&](bool commit) {
        try {
            CombatWeaponLayers input;
            input.loop = loop.isChecked();
            input.behind = behind.isChecked();
            auto track = [&](const QStringList &files) {
                auto a = importCombatLayerFiles(files, fps.value());
                if (anchor.isChecked())
                    a.anchor = {x.value(), y.value()};
                return a;
            };
            if (!body.isEmpty())
                input.body = track(body);
            for (const auto &s : weapons)
                input.weapons << CombatWeaponTrack{s.items, track(s.files)};
            auto candidate = importCombatWeaponLayers(base, target, input);
            if (commit) {
                result = std::move(candidate);
                dialog.accept();
                return;
            }
            const auto data = candidate.bodyAnimationData();
            const auto art = ActorArt::loadBody(candidate.rom(), target.classId,
                                                data->classes().initialCurrentClass(target.classId),
                                                target.flags >> 1, target.flags & 1, data);
            PosePlaybackSource playback{candidate.rom(), art,
                                        combatAnimationPose(candidate, target)};
            playback.appearance = BodyAppearance{quint16(items.currentData().toInt()), quint8(0)};
            const auto rendered = playback.capture();
            if (!rendered)
                throw Error("No visible frame in this pose");
            picture.setPixmap(QPixmap::fromImage(rendered->composite(0))
                                  .scaled(260, 170, Qt::KeepAspectRatio, Qt::FastTransformation));
            message.setText("First game frame with " + items.currentText());
        } catch (const std::exception &e) {
            message.setText(QString::fromUtf8(e.what()));
            picture.clear();
        }
    };
    QObject::connect(preview, &QPushButton::clicked, &dialog, [&] { apply(false); });
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] { apply(true); });
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    dialog.exec();
    return result;
}
} // namespace lordly
