#include "app/scene_launch_settings.h"
#include "engine/class_data.h"
#include "engine/save_document.h"
#include "engine/text.h"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace lordly {
void SceneLaunchSettings::build(QVBoxLayout *layout, const Rom &rom) {
    launchContextUi_ = new QWidget;
    launchContextUi_->setObjectName("sceneLaunchContextSetup");
    auto contextRow = new QHBoxLayout(launchContextUi_);
    contextRow->setContentsMargins(0, 0, 0, 0);
    contextRow->addWidget(new QLabel("Launch context"));
    launchContext_ = new QComboBox;
    launchContext_->setObjectName("sceneLaunchContext");
    launchContext_->setToolTip("Choose the event whose preceding scene supplies Actors, dialogue "
                               "and scenery. This does not change the ROM.");
    contextRow->addWidget(launchContext_, 1);
    layout->addWidget(launchContextUi_);
    sampleFlagsButton_ = new QPushButton("Test story flags…");
    sampleFlagsButton_->setObjectName("sceneSampleFlags");
    sampleFlagsButton_->hide();
    layout->addWidget(sampleFlagsButton_);
    connect(sampleFlagsButton_, &QPushButton::clicked, this, [this] {
        if (!launch_.refreshAnswers || launchContext_->currentIndex() < 0)
            return;
        const auto &plan = launch_.launchPlans[launchContext_->currentIndex()];
        QMap<int, QComboBox *> values;
        for (int id : launch_.sampleFlags.keys())
            values[id] = nullptr;
        if (plan.decision)
            for (int id : plan.decision->missingFlags)
                values[id] = nullptr;
        QDialog dialog(sampleFlagsButton_);
        dialog.setWindowTitle("Story flags before the answer");
        auto form = new QFormLayout(&dialog);
        form->addRow(new QLabel("Choose a sample campaign state for this preview."));
        for (auto it = values.begin(); it != values.end(); ++it) {
            auto input = new QComboBox;
            it.value() = input;
            input->setObjectName(QString("sampleFlag%1").arg(it.key()));
            input->addItems({"Unknown", "Off", "On"});
            if (launch_.sampleFlags.contains(it.key()))
                input->setCurrentIndex(launch_.sampleFlags[it.key()] ? 2 : 1);
            const int row = plan.site.isEmpty() ? -1 : SceneEvents::site(plan.site).row;
            form->addRow(launch_.flagNames.value(it.key(), EventScript::flagName(it.key(), row)),
                         input);
        }
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted)
            return;
        for (auto it = values.cbegin(); it != values.cend(); ++it) {
            const int value = it.value()->currentIndex();
            if (value)
                launch_.sampleFlags[it.key()] = value == 2;
            else
                launch_.sampleFlags.remove(it.key());
        }
        launch_.refreshAnswers();
        emit changed();
    });
    connect(launchContext_, &QComboBox::currentIndexChanged, this,
            &SceneLaunchSettings::contextChanged);
    launchContextUi_->hide();
    storyCastUi_ = new QWidget;
    storyCastUi_->setObjectName("sceneCastSetup");
    auto castRow = new QGridLayout(storyCastUi_);
    castRow->setContentsMargins(0, 0, 0, 0);
    castRow->addWidget(new QLabel("Primary class"), 0, 0);
    castRow->addWidget(new QLabel("Current class"), 1, 0);
    const auto classes = ClassData::load(rom);
    launch_.classCount = int(classes.entries().size());
    const auto sample = SceneStoryCast::sample();
    castSource_ = new QLabel("Sample cast");
    castSource_->setObjectName("sceneCastSource");
    castSource_->setWordWrap(true);
    auto changedCast = [this] {
        if (!launch_.storyCastEnabled)
            return;
        armyCastActive_ = false;
        castSource_->setText("Manual preview cast");
        emit changed();
    };
    for (int i = 0; i < 5; ++i) {
        auto choice = storyCast_[i] = new QComboBox;
        auto secondary = storySecondary_[i] = new QComboBox;
        choice->setObjectName(QString("sceneCast%1").arg(i));
        secondary->setObjectName(QString("sceneCastSecondary%1").arg(i));
        choice->setAccessibleName(QString("Actor %1 primary class").arg(i));
        secondary->setAccessibleName(QString("Actor %1 current class").arg(i));
        choice->setToolTip("Primary class controls this story Actor's dialogue branch.");
        secondary->setToolTip("Current class supplied by the launch event. Changing it keeps the "
                              "primary class unchanged.");
        for (int id : SceneStoryCast::choices())
            if (id < launch_.classCount)
                choice->addItem(decodeText(classes.entries()[id].name), id);
        for (int id = 1; id < launch_.classCount; ++id)
            secondary->addItem(decodeText(classes.entries()[id].name), id);
        choice->setCurrentIndex(choice->findData(sample[i].primary));
        secondary->setCurrentIndex(secondary->findData(sample[i].secondary));
        castRow->addWidget(choice, 0, i + 1);
        castRow->addWidget(secondary, 1, i + 1);
        castRow->setColumnStretch(i + 1, 1);
        connect(choice, &QComboBox::currentIndexChanged, this, [this, i, changedCast] {
            const QSignalBlocker guard(storySecondary_[i]);
            storySecondary_[i]->setCurrentIndex(
                storySecondary_[i]->findData(storyCast_[i]->currentData()));
            changedCast();
        });
        connect(secondary, &QComboBox::currentIndexChanged, this, changedCast);
    }
    auto castTools = new QHBoxLayout;
    armyCast_ = new QPushButton("Use current army");
    armyCast_->setObjectName("sceneUseArmyCast");
    armyCast_->setEnabled(false);
    armyCast_->setToolTip("Select this story's cast from the current Save workspace roster, "
                          "including native eligibility and fallbacks.");
    savedCast_ = new QPushButton("Use saved launch cast");
    savedCast_->setObjectName("sceneUseSavedCast");
    savedCast_->setEnabled(false);
    savedCast_->setToolTip("Use the five class pairs stored in the Save workspace's selected slot. "
                           "This does not rerun the story event's army selection.");
    auto resetCast = new QPushButton("Use sample cast");
    resetCast->setObjectName("sceneResetCast");
    castTools->addWidget(armyCast_);
    castTools->addWidget(savedCast_);
    castTools->addWidget(resetCast);
    castTools->addWidget(castSource_, 1);
    castRow->addLayout(castTools, 2, 0, 1, 6);
    auto applyCast = [this](const std::array<StoryCastMember, 5> &cast, const QString &source) {
        armyCastActive_ = false;
        for (int i = 0; i < 5; ++i) {
            const QSignalBlocker primary(storyCast_[i]), secondary(storySecondary_[i]);
            storyCast_[i]->setCurrentIndex(storyCast_[i]->findData(cast[i].primary));
            storySecondary_[i]->setCurrentIndex(storySecondary_[i]->findData(cast[i].secondary));
        }
        castSource_->setText(source);
        if (launch_.storyCastEnabled)
            emit changed();
    };
    connect(resetCast, &QPushButton::clicked, this,
            [applyCast] { applyCast(SceneStoryCast::sample(), "Sample cast"); });
    connect(armyCast_, &QPushButton::clicked, this, [this] {
        try {
            loadArmyCast();
            armyCastActive_ = true;
            if (launch_.storyCastEnabled)
                emit changed();
        } catch (const Error &e) {
            castSource_->setText(QString("Cast unchanged: %1").arg(QString::fromUtf8(e.what())));
        }
    });
    connect(savedCast_, &QPushButton::clicked, this, [this, applyCast] {
        try {
            const auto save = launch_.saveProvider ? launch_.saveProvider() : nullptr;
            if (!save)
                throw Error("Open a save in the Save workspace and select a slot first");
            const auto cast = launch_.roster(*save, false);
            const auto slot = save->selectedSlot();
            applyCast(cast, slot < 0     ? "Saved launch cast from the open runtime state"
                            : slot == 15 ? "Saved launch cast from the suspend slot"
                                         : QString("Saved launch cast from slot %1").arg(slot + 1));
        } catch (const Error &e) {
            castSource_->setText(QString("Cast unchanged: %1").arg(QString::fromUtf8(e.what())));
        }
    });
    storyCastUi_->hide();
    layout->addWidget(storyCastUi_);
}

void SceneLaunchSettings::reset() {
    launchContextUi_->hide();
    storyCastUi_->hide();
    sampleFlagsButton_->hide();
}
void SceneLaunchSettings::populate() {
    const auto previousContext = launchContext_->currentData().toString();
    {
        const QSignalBlocker block(launchContext_);
        launchContext_->clear();
        for (const auto &plan : launch_.launchPlans)
            launchContext_->addItem(plan.name, plan.id);
        const int previous = launchContext_->findData(previousContext);
        if (previous >= 0)
            launchContext_->setCurrentIndex(previous);
        launchContextUi_->setVisible(
            launch_.launchPlans.size() > 1 ||
            (!launch_.launchPlans.isEmpty() && (launch_.launchPlans.first().steps.size() > 1 ||
                                                launch_.launchPlans.first().tailCall >= 0)));
    }
    storyCastUi_->setVisible(launch_.storyCastEnabled);
}
void SceneLaunchSettings::selectEvent(int row, int requestOffset) {
    const int index = launch_.eventIndex(row, requestOffset);
    if (index >= launchContext_->count()) {
        const auto &plan = launch_.launchPlans[index];
        launchContext_->addItem(plan.name, plan.id);
        launchContextUi_->show();
    }
    launchContext_->setCurrentIndex(index);
}

void SceneLaunchSettings::enableSave() {
    savedCast_->setEnabled(bool(launch_.saveProvider));
    armyCast_->setEnabled(bool(launch_.saveProvider));
}

void SceneLaunchSettings::setImported(bool imported) {
    launchContext_->setEnabled(!imported);
    storyCastUi_->setEnabled(!imported);
}
void SceneLaunchSettings::setClasses(const ClassData &classes) {
    launch_.classCount = int(classes.entries().size());
    bool removed = false;
    for (int i = 0; i < 5; ++i) {
        const QSignalBlocker primary(storyCast_[i]), secondary(storySecondary_[i]);
        for (int row = 0; row < storyCast_[i]->count(); ++row)
            storyCast_[i]->setItemText(
                row, decodeText(classes.entries()[storyCast_[i]->itemData(row).toInt()].name));
        const int prior = storySecondary_[i]->currentData().toInt();
        storySecondary_[i]->clear();
        for (int id = 1; id < launch_.classCount; ++id)
            storySecondary_[i]->addItem(decodeText(classes.entries()[id].name), id);
        const int selected =
            prior > 0 && prior < launch_.classCount ? prior : storyCast_[i]->currentData().toInt();
        removed |= selected != prior;
        storySecondary_[i]->setCurrentIndex(storySecondary_[i]->findData(selected));
    }
    if (removed)
        castSource_->setText("A removed preview class was reset to its primary class");
}
void SceneLaunchSettings::loadArmyCast() {
    const auto save = launch_.saveProvider ? launch_.saveProvider() : nullptr;
    if (!save)
        throw Error("Open a save in the Save workspace and select a slot first");
    const auto cast = launch_.roster(*save, true);
    for (int i = 0; i < 5; ++i) {
        const QSignalBlocker first(storyCast_[i]), second(storySecondary_[i]);
        storyCast_[i]->setCurrentIndex(storyCast_[i]->findData(cast[i].primary));
        storySecondary_[i]->setCurrentIndex(storySecondary_[i]->findData(cast[i].secondary));
    }
    const int slot = save->selectedSlot();
    castSource_->setText(slot < 0     ? "Current army from the open runtime state"
                         : slot == 15 ? "Current army from the suspend slot"
                                      : QString("Current army from slot %1").arg(slot + 1));
}

SceneLaunchPlan SceneLaunchSettings::selectedPlan(bool imported) {
    const auto plan = launch_.planFor(launchContext_->currentIndex());
    sampleFlagsButton_->setVisible(!imported &&
                                   ((plan.decision && !plan.decision->missingFlags.isEmpty()) ||
                                    !launch_.sampleFlags.isEmpty()));

    return plan;
}
std::array<StoryCastMember, 5> SceneLaunchSettings::cast() {
    if (launch_.storyCastEnabled && armyCastActive_ && launch_.saveProvider &&
        launch_.saveProvider())
        loadArmyCast();

    std::array<StoryCastMember, 5> result;
    for (int i = 0; i < 5; ++i)
        result[i] = {quint8(storyCast_[i]->currentData().toInt()),
                     quint8(storySecondary_[i]->currentData().toInt())};

    return result;
}
} // namespace lordly
