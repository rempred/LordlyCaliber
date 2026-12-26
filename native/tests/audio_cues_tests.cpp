#include "app/actor_pose_editor.h"
#include "app/audio_editor.h"
#include "app/theme.h"
#include "app/sound_output.h"
#include "app/audio_cue_view.h"
#include <QDoubleSpinBox>
#include <QFontDatabase>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QScrollArea>
#include "app/attack_effect_editor.h"
#include "app/attack_audio_editor.h"
#include "engine/animation_descriptor.h"
#include "engine/audio_cues.h"
#include "engine/audio_export.h"
#include "engine/custom_music.h"
#include "engine/midi_to_libmus.h"
#include "engine/sound_preview.h"
#include "engine/sound_parts.h"
#include "engine/vadpcm_encoder.h"
#include "rebuild/compiler.h"
#include "rebuild/rebuild_pipeline.h"
#include "third_party/vadpcm/codec/vadpcm.h"
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QComboBox>
#include <QCheckBox>
#include <QSpinBox>
#include <QTimer>
#include <QFile>
#include <QDir>
#include <QProcess>
#include <QPushButton>
#include <QSlider>
#include <QTableWidget>
#include <QTreeWidget>
#include <QTemporaryDir>
#include <QtEndian>
#include <QtTest>
#include <algorithm>
using namespace lordly;
class AudioCuesTests : public QObject {
    Q_OBJECT
    Rom rom() {
        return Rom::open(qEnvironmentVariable("LORDLY_TEST_ROM"));
    }
    QJsonArray rows(const QVector<AudioCue> &cues) {
        QJsonArray out;
        for (const auto &c : cues)
            out.append(QJsonArray{c.tick, c.cue, c.request, c.context});
        return out;
    }
  private slots:
    void nativePartSources() {
        const auto original=rom();
        AttackSound source;source.request=303;source.enemyRequest=304;source.name="Gaze opening";
        const auto baseline=renderAuthoredSound(original,source);
        QCOMPARE(baseline.parts.size(),5);
        for(int i=0;i<5;++i) {
            const auto part=isolateSoundPart(original,source,i);
            QCOMPARE(part.state.size(),soundPartStateSize);
            const auto isolated=renderAuthoredSound(original,part);
            QCOMPARE(isolated.parts.size(),1);
            QCOMPARE(isolated.parts[0].sampleRomOffset,baseline.parts[i].sampleRomOffset);
            QVERIFY(!isolated.pcm.isEmpty());
            // Isolating a voice retains its native duration. Moving a 60 Hz
            // event can change sample rounding by one 32 kHz output frame.
            QVERIFY(qAbs(isolated.pcm.size()-baseline.parts[i].pcm.size())<=4);
            if(baseline.parts[i].tick%3==0)QCOMPARE(isolated.pcm,baseline.parts[i].pcm);
        }
        auto changed=source;
        setSoundPartTime(original,changed,3,15);
        QCOMPARE(changed.parts[0].toObject()["tick"].toInt(),15);
        auto edited=renderAuthoredSound(original,changed);
        QCOMPARE(edited.parts[3].tick,15);
        for(int i:{0,1,2,4})QCOMPARE(edited.parts[i].pcm,baseline.parts[i].pcm);
        QCOMPARE(AttackSound::fromJson(changed.json()),changed);
        // Import one selected part without changing the other four definitions.
        AttackSound tone;tone.name="Replacement";tone.pcm=QByteArray(3200,0);
        for(int i=0;i<1600;++i)qToLittleEndian<qint16>(i%16<8?8000:-8000,tone.pcm.data()+i*2);
        replaceSoundPart(original,changed,1,tone);
        QCOMPARE(changed.parts.size(),2);QCOMPARE(source.parts.size(),0);
        const auto replaced=renderAuthoredSound(original,changed);
        QVERIFY(replaced.parts[1].pcm!=baseline.parts[1].pcm);
        for(int i:{0,2,4})QCOMPARE(replaced.parts[i].pcm,baseline.parts[i].pcm);
        // Inspect the actual private carrier execution, not the UI's list of
        // logical parts. Unedited notes must retain their samples and PCM.
        for(int side:{0,1}) {
            const auto expected=renderAuthoredSound(original,source,side);
            AudioCue cue{0,-1,-2};cue.source=changed.json();cue.variant=side;
            const auto actual=renderSoundTimeline(original,{cue,{180,-1,303}},0,{},true);
            for(int i:{0,2,4}) {
                const auto &part=expected.parts[i];bool found=false;
                for(const auto &played:actual.parts)
                    if(played.tick==part.tick && played.sampleRomOffset==part.sampleRomOffset &&
                       u32(played.state,0x13c)==u32(part.state,0x13c) && u32(played.state,0x140)==u32(part.state,0x140)) {
                        QCOMPARE(played.pcm,part.pcm);found=true;break;
                    }
                QVERIFY2(found,qPrintable(QString("Missing untouched part %1, side %2").arg(i).arg(side)));
            }
            QVERIFY(std::any_of(actual.parts.begin(),actual.parts.end(),[&](const auto &p){return p.tick==15 && p.sampleRomOffset==expected.parts[3].sampleRomOffset;}));
            int later=0;for(const auto &p:actual.parts)if(p.tick>=360)++later;
            QCOMPARE(later,5); // A later unrelated sound still uses the retail bank.
        }
        auto delayed=source;setSoundPartTime(original,delayed,4,1200);
        AudioCue late{0,-1,-2};late.source=delayed.json();
        const auto longPreview=renderSoundTimeline(original,{late},0,{},true);
        QVERIFY(std::any_of(longPreview.parts.begin(),longPreview.parts.end(),[&](const auto &p){return p.tick==1200 && p.sampleRomOffset==baseline.parts[4].sampleRomOffset;}));
        AttackSound donor;donor.request=305;donor.name="Whole impact";
        auto whole=source;replaceSoundPart(original,whole,1,donor);
        AudioCue wholeCue{0,-1,-2};wholeCue.source=whole.json();
        const auto nested=renderSoundTimeline(original,{wholeCue},0,{},true);
        const auto donorPreview=renderSoundPreview(original,305,{},true);
        for(const auto &part:donorPreview.parts)
            QVERIFY(std::any_of(nested.parts.begin(),nested.parts.end(),[&](const auto &p){
                return p.tick==baseline.parts[1].tick+part.tick && p.sampleRomOffset==part.sampleRomOffset;}));
    }
    void partAuthoringUi() {
        auto p=Project::fromRom(rom());p.loadAttacks();const auto unchanged=p.manifest();
        AttackAudioEditor ui(&p,25,{});ui.show();
        auto rows=ui.findChild<QTreeWidget *>("attackSoundRows");
        QTRY_VERIFY_WITH_TIMEOUT(rows->topLevelItemCount()==2 && rows->topLevelItem(0)->childCount()==5,30000);
        rows->setCurrentItem(rows->topLevelItem(0)->child(1));
        QTimer::singleShot(0,[&] {
            auto dialog=QApplication::activeModalWidget();QVERIFY(dialog);
            auto choices=dialog->findChild<QTreeWidget *>("attackSoundChoice");QVERIFY(choices);
            QTRY_VERIFY_WITH_TIMEOUT(choices->topLevelItemCount()==2 && choices->topLevelItem(0)->childCount()==5 && choices->topLevelItem(1)->childCount()==3,30000);
            QVERIFY(choices->topLevelItem(0)->isExpanded());QVERIFY(choices->topLevelItem(1)->isExpanded());
            choices->setCurrentItem(choices->topLevelItem(0)->child(4));
            dialog->findChild<QSlider *>("audioVolume")->setValue(0);
            dialog->findChild<QPushButton *>("audioPlay")->click();
            auto output=dynamic_cast<SoundOutput *>(dialog->findChild<QObject *>("audioOutput"));QVERIFY(output);QVERIFY(output->frameCount()>0);
            dialog->findChild<QPushButton *>("audioStop")->click();
            dialog->grab().save(QDir::tempPath()+"/audio-parts-donor.png");
            dialog->findChild<QPushButton *>("confirmCopyAttackSounds")->click();
        });
        ui.findChild<QPushButton *>("copyAttackSounds")->click();
        QCOMPARE(ui.audio().sounds[0].parts.size(),1);
        auto edit=ui.audio().sounds[0].parts[0].toObject();QCOMPARE(edit["index"].toInt(),1);
        QVERIFY(edit["source"].toObject()["name"].toString().endsWith("part 5"));
        QTRY_VERIFY_WITH_TIMEOUT(ui.findChild<QDoubleSpinBox *>("partTime_0_1"),30000);
        ui.findChild<QDoubleSpinBox *>("partTime_0_1")->setValue(.75);
        QCOMPARE(ui.audio().sounds[0].parts[0].toObject()["tick"].toInt(),45);
        // Rebuilding asynchronous previews must not temporarily retarget the
        // selected part to its full-sound header.
        QCOMPARE(ui.findChild<QPushButton *>("removeAttackSound")->text(),QString("Mute part"));
        QTRY_VERIFY_WITH_TIMEOUT(rows->topLevelItem(0)->childCount()==5,30000);
        rows->setCurrentItem(rows->topLevelItem(0)->child(3));
        QTimer::singleShot(0,[&] {
            auto dialog=QApplication::activeModalWidget();QVERIFY(dialog);
            auto choices=dialog->findChild<QTreeWidget *>("attackSoundChoice");
            QTRY_VERIFY_WITH_TIMEOUT(choices->topLevelItemCount()==2 && choices->topLevelItem(1)->childCount()==3,30000);
            choices->setCurrentItem(choices->topLevelItem(1));
            dialog->findChild<QPushButton *>("confirmCopyAttackSounds")->click();
        });
        ui.findChild<QPushButton *>("copyAttackSounds")->click();
        QCOMPARE(ui.audio().sounds[0].parts.size(),2);
        const auto whole=AttackSound::fromJson(ui.audio().sounds[0].parts[1].toObject()["source"].toObject());
        QVERIFY(whole.state.isEmpty());QCOMPARE(whole.cue,160);
        QTRY_VERIFY_WITH_TIMEOUT(rows->topLevelItem(0)->childCount()==5,30000);
        ui.grab().save(QDir::tempPath()+"/audio-parts-authored.png");
        QCOMPARE(p.manifest(),unchanged); // Dialog edits stay staged until its parent applies them.
        // Moving from a selected part to Mute must not retarget the action.
        auto selectedPart=rows->topLevelItem(0)->child(4);
        QTest::mouseClick(rows->viewport(),Qt::LeftButton,Qt::NoModifier,rows->visualItemRect(selectedPart).center());
        for(int i=3;i>=0;--i)QTest::mouseMove(rows->viewport(),rows->visualItemRect(rows->topLevelItem(0)->child(i)).center());
        QTest::mouseMove(rows->viewport(),rows->visualItemRect(rows->topLevelItem(0)).center());
        QCOMPARE(rows->currentItem(),selectedPart);
        // A held-button move must not turn selection into a sweep of rows either.
        QTest::mousePress(rows->viewport(),Qt::LeftButton,Qt::NoModifier,rows->visualItemRect(selectedPart).center());
        const auto overHeader=rows->visualItemRect(rows->topLevelItem(0)).center();
        QMouseEvent drag(QEvent::MouseMove,overHeader,rows->viewport()->mapToGlobal(overHeader),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(rows->viewport(),&drag);
        QTest::mouseRelease(rows->viewport(),Qt::LeftButton,Qt::NoModifier,rows->visualItemRect(rows->topLevelItem(0)).center());
        QCOMPARE(rows->currentItem(),selectedPart);
        auto mute=ui.findChild<QPushButton *>("removeAttackSound");
        QTest::mouseMove(mute);QCOMPARE(mute->text(),QString("Mute part"));QTest::mouseClick(mute,Qt::LeftButton);
        QCOMPARE(ui.audio().sounds.size(),2);
        const auto muted=ui.audio().sounds[0].parts.last().toObject();
        QCOMPARE(muted["index"].toInt(),4);QVERIFY(muted["muted"].toBool());
    }
    void individualSoundParts() {
        const auto source = rom();
        for (int request : {303, 304, 305, 306}) {
            QProcess proof;
            proof.start("node", {QString::fromUtf8(LORDLY_SOURCE_DIR) + "/tests/sound-preview-mips.cjs",
                                  qEnvironmentVariable("LORDLY_TEST_ROM"), QString::number(request)});
            QVERIFY(proof.waitForFinished(30000));
            QCOMPARE(proof.exitCode(), 0);
            const auto reference = QJsonDocument::fromJson(proof.readAllStandardOutput()).object();
            const auto parts = reference["parts"].toArray();
            const auto separated = renderSoundPreview(source, request, {}, true);
            QCOMPARE(separated.pcm, renderSoundPreview(source, request).pcm);
            QCOMPARE(separated.parts.size(), (QMap<int,int>{{303,5},{304,5},{305,3},{306,3}}.value(request)));
            QCOMPARE(separated.parts.size(), parts.size());
            QVector<int> sum(separated.pcm.size() / 2, 0);
            for (int i = 0; i < parts.size(); ++i) {
                const auto &part = separated.parts[i];
                const auto expected = parts[i].toObject();
                QCOMPARE(part.tick, expected["tick"].toInt());
                QCOMPARE(part.voice, expected["voice"].toInt());
                QCOMPARE(part.sampleRomOffset, quint32(expected["sampleRomOffset"].toDouble()));
                QVERIFY(!part.pcm.isEmpty());
                const auto at = qint64(part.tick) * 32000 / 60 * 2;
                QVERIFY(at + part.pcm.size() / 2 <= sum.size());
                for (qsizetype n = 0; n < part.pcm.size() / 2; ++n)
                    sum[at+n] += qFromLittleEndian<qint16>(part.pcm.constData()+n*2);
                qInfo() << "request" << request << "part" << i+1 << "audio tick" << part.tick
                        << "frames" << part.pcm.size()/4;
            }
            for (qsizetype n = 0; n < sum.size(); ++n) {
                const int full = qFromLittleEndian<qint16>(separated.pcm.constData()+n*2);
                // Each isolated PCM rounds once; the full mix rounds after summing.
                QVERIFY(qAbs(qBound(-32768,sum[n],32767)-full) <= separated.parts.size());
            }
        }
    }
    void individualSoundPartsUi() {
        auto project = Project::fromRom(rom()); project.loadAttacks();
        const auto before = project.manifest();
        AttackEffectEditor editor(&project,25,2); editor.show();
        auto plays = editor.findChild<QTreeWidget *>("audioCueTable");
        QTRY_COMPARE_WITH_TIMEOUT(plays->topLevelItemCount(),6,30000);
        QTRY_COMPARE_WITH_TIMEOUT(plays->topLevelItem(0)->childCount(),5,30000);
        QTRY_COMPARE_WITH_TIMEOUT(plays->topLevelItem(1)->childCount(),3,30000);
        QVERIFY(!editor.findChild<QComboBox *>("audioSoundParts"));
        QVERIFY(plays->topLevelItem(1)->text(1).contains("repeat 1/5"));
        const int request = plays->topLevelItem(1)->data(2,Qt::UserRole).toInt();
        const auto sound = renderSoundPreview(project.rom(), request, {}, true);
        const int selected = 2;
        QVERIFY(sound.parts[selected].pcm.size()!=sound.pcm.size());
        editor.findChild<QSlider *>("audioVolume")->setValue(0);
        plays->setCurrentItem(plays->topLevelItem(1)->child(selected));
        auto output = dynamic_cast<SoundOutput *>(editor.findChild<QObject *>("audioOutput")); QVERIFY(output);
        editor.findChild<QPushButton *>("audioPlay")->click();
        QTRY_COMPARE_WITH_TIMEOUT(output->frameCount(),sound.parts[selected].pcm.size()/4,10000);
        QVERIFY(editor.findChild<QLabel *>("audioPlaybackStatus")->text().startsWith("Playing part 3"));
        editor.findChild<QPushButton *>("audioStop")->click();
        plays->setCurrentItem(plays->topLevelItem(1)); plays->itemDoubleClicked(plays->topLevelItem(1),1);
        QTRY_COMPARE_WITH_TIMEOUT(output->frameCount(),sound.pcm.size()/4,10000);
        editor.findChild<QPushButton *>("audioStop")->click();
        // All controls must remain reachable at the dialog's smallest size,
        // even with the expanded multi-part cue list and playback status.
        editor.resize(editor.minimumSizeHint().expandedTo(editor.minimumSize()));
        auto position=editor.findChild<QLabel *>("audioCuePosition");
        QTRY_VERIFY_WITH_TIMEOUT(plays->mapTo(&editor,QPoint(0,plays->height())).y()<=position->mapTo(&editor,QPoint()).y(),2000);
        for(const auto name:{"attackEffectPreview","effectPlay","audioPlay","editAttackSounds","effectButtons"}) {
            auto control=editor.findChild<QWidget *>(name);QVERIFY(control);
            QTRY_VERIFY2_WITH_TIMEOUT(control->visibleRegion().contains(control->rect()),name,2000);
        }
        qInfo()<<"Effect dialog minimum"<<editor.size();
        editor.grab().save(QDir::tempPath()+"/audio-layout-minimum.png");
        AttackAudioEditor sounds(&project,25,{}); sounds.show();
        auto groups = sounds.findChild<QTreeWidget *>("attackSoundRows");
        QTRY_COMPARE_WITH_TIMEOUT(groups->topLevelItemCount(),2,30000);
        QTRY_COMPARE_WITH_TIMEOUT(groups->topLevelItem(0)->childCount(),5,30000);
        QTRY_COMPARE_WITH_TIMEOUT(groups->topLevelItem(1)->childCount(),3,30000);
        QVERIFY(!sounds.findChild<QComboBox *>("audioSoundParts"));
        groups->setCurrentItem(groups->topLevelItem(1)->child(selected));
        sounds.findChild<QSlider *>("audioVolume")->setValue(0);
        sounds.findChild<QPushButton *>("audioPlay")->click();
        output = dynamic_cast<SoundOutput *>(sounds.findChild<QObject *>("audioOutput")); QVERIFY(output);
        QTRY_COMPARE_WITH_TIMEOUT(output->frameCount(),sound.parts[selected].pcm.size()/4,10000);
        QVERIFY(sounds.findChild<QPushButton *>("replaceAttackSound")->isEnabled());
        sounds.findChild<QPushButton *>("audioStop")->click();
        groups->setCurrentItem(groups->topLevelItem(1));
        QVERIFY(sounds.findChild<QPushButton *>("replaceAttackSound")->isEnabled());
        sounds.grab().save(QDir::tempPath()+"/audio-table-editor.png");
        QVERIFY(!sounds.audio().enabled); QCOMPARE(project.manifest(),before);
    }
    void soundAuthoringEntryPoints() {
        try {
            auto p=Project::fromRom(rom());p.loadAttacks();
            const auto before=p.manifest();AttackAudioEditor ui(&p,25,{});
            ui.show();auto rows=ui.findChild<QTreeWidget *>("attackSoundRows");
            QTRY_COMPARE_WITH_TIMEOUT(rows->topLevelItemCount(),2,30000);
            const auto timing=qobject_cast<QComboBox *>(rows->itemWidget(rows->topLevelItem(0),1));
            QVERIFY(timing->width()>=timing->fontMetrics().horizontalAdvance(timing->currentText())+20);
            QVERIFY(!ui.audio().enabled); // Looking at original sounds must not author an override.
            qobject_cast<QDoubleSpinBox *>(rows->itemWidget(rows->topLevelItem(0),2))->setValue(0.43);
            QCOMPARE(ui.audio().sounds[0].delay,13);
            QCOMPARE(ui.audio().sounds[0].anchor,159);QCOMPARE(ui.audio().sounds[1].anchor,160);
            rows->setCurrentItem(rows->topLevelItem(0));
            QTimer::singleShot(0,[&] {
                auto dialog=QApplication::activeModalWidget();QVERIFY(dialog);
                auto source=dialog->findChild<QComboBox *>("attackSoundSource");QVERIFY(source);
                source->setCurrentIndex(source->findData(38));source->activated(source->currentIndex());
                auto choices=dialog->findChild<QTreeWidget *>("attackSoundChoice");
                QTRY_VERIFY_WITH_TIMEOUT(choices->topLevelItemCount()>0 && choices->topLevelItem(0)->text(0).contains("Petrify"),30000);
                QTRY_VERIFY_WITH_TIMEOUT(dialog->findChild<QPushButton *>("confirmCopyAttackSounds")->isEnabled(),30000);
                dialog->findChild<QPushButton *>("confirmCopyAttackSounds")->click();
            });
            ui.findChild<QPushButton *>("replaceAttackSound")->menu()->actions().first()->trigger();
            QCOMPARE(ui.audio().sounds[0].cue,175);QCOMPARE(ui.audio().sounds[0].anchor,159);
            QCOMPARE(ui.audio().sounds[0].delay,13);QCOMPARE(ui.audio().sounds[1].anchor,160);
            const auto authored=ui.audio();AttackEffectEditor outer(&p,25,2);
            outer.findChild<QPushButton *>("editAttackSounds")->click();
            auto embedded=outer.findChild<AttackAudioEditor *>("attackAudioEditor");
            QVERIFY(embedded && !embedded->isWindow());
            embedded->setAudio(authored);
            QCOMPARE(outer.visual().audio,authored);
            outer.findChild<QPushButton *>("effectUndo")->click();QVERIFY(!outer.visual().audio.enabled);
            outer.findChild<QPushButton *>("effectRedo")->click();QCOMPARE(outer.visual().audio,authored);
            ui.findChild<QPushButton *>("restoreAttackSounds")->click();QVERIFY(!ui.audio().enabled);
            ui.grab().save(QDir::tempPath()+"/audio-simplified.png");
            QTimer::singleShot(0,[&] {
                auto dialog=QApplication::activeModalWidget();QVERIFY(dialog);
                auto source=dialog->findChild<QComboBox *>("attackSoundSource");source->setCurrentIndex(source->findData(38));source->activated(source->currentIndex());
                auto choices=dialog->findChild<QTreeWidget *>("attackSoundChoice");
                QTRY_VERIFY_WITH_TIMEOUT(choices->topLevelItemCount()>0 && choices->topLevelItem(0)->text(0).contains("Petrify"),30000);
                QTRY_VERIFY_WITH_TIMEOUT(dialog->findChild<QPushButton *>("confirmCopyAttackSounds")->isEnabled(),30000);
                dialog->findChild<QPushButton *>("confirmCopyAttackSounds")->click();
            });
            ui.findChild<QPushButton *>("copyAttackSounds")->click();
            QCOMPARE(ui.audio().sounds.size(),2);QCOMPARE(ui.audio().sounds[0].cue,175);
            QCOMPARE(ui.audio().sounds[0].anchor,159);QCOMPARE(ui.audio().sounds[0].delay,0);
            QCOMPARE(p.manifest(),before);
        } catch(const std::exception &e){QFAIL(e.what());}
    }
    void synchronizedSoundTimeline() {
        const auto source=rom();
        EffectPlayer player(source);EffectPlayer::Scene scene;scene.targetCount=1;
        player.start(105,scene);while(player.advance()){}
        const auto cues=player.audioCues();QCOMPARE(cues.size(),2);
        auto mix=renderSoundTimeline(source,cues,player.tick());
        // Original game queue + libmus instruction trace: IDs and durations are
        // obtained downstream of dispatch, independently of the host renderer.
        QJsonArray scheduled;
        for(const auto &cue:cues)scheduled.append(QJsonObject{{"tick",cue.tick},{"request",cue.request}});
        QProcess proof;
        proof.start("node", {QString::fromUtf8(LORDLY_SOURCE_DIR)+"/tests/sound-preview-mips.cjs",
            qEnvironmentVariable("LORDLY_TEST_ROM"), "303", QString::fromUtf8(QJsonDocument(scheduled).toJson(QJsonDocument::Compact))});
        QVERIFY(proof.waitForFinished(30000));QCOMPARE(proof.exitCode(),0);
        const auto expected=QJsonDocument::fromJson(proof.readAllStandardOutput()).object();
        QCOMPARE(mix.voices,expected["voices"].toInt());
        QCOMPARE(mix.ticks,qMax(player.tick()*2,expected["ticks"].toInt()));
        // The same request twice in a single queue update is coalesced by the
        // game. Summing two independent renders would double the sound.
        const auto single=renderSoundTimeline(source,{{0,-1,305}},0);
        const auto duplicate=renderSoundTimeline(source,{{0,-1,305},{0,-1,305}},0);
        QCOMPARE(duplicate.pcm,single.pcm);QCOMPARE(duplicate.voices,single.voices);
        auto p=Project::fromRom(source);p.loadAttacks();AttackEffectEditor ui(&p,25,2);ui.resize(1000,700);ui.show();
        auto play=ui.findChild<QPushButton *>("effectPlay");
        QTRY_VERIFY_WITH_TIMEOUT(play->isEnabled(),30000);
        ui.findChild<QSlider *>("audioVolume")->setValue(0);
        auto table=ui.findChild<QTreeWidget *>("audioCueTable");auto pos=ui.findChild<QLabel *>("audioCuePosition");
        // Cue discovery changes the table height asynchronously. Let Qt deliver
        // the resulting LayoutRequest before checking the displayed geometry.
        QTRY_VERIFY_WITH_TIMEOUT(!QRect(table->mapTo(&ui,QPoint()),table->size()).intersects(
                                     QRect(pos->mapTo(&ui,QPoint()),pos->size())),2000);
        for(auto label:ui.findChildren<QLabel *>())QVERIFY(!label->text().contains(QString::fromUtf8("Â")));
        play->click();QTRY_COMPARE_WITH_TIMEOUT(play->text(),QString("Pause"),30000);
        QTest::qWait(250);play->click();const auto paused=pos->text();QTest::qWait(150);QCOMPARE(pos->text(),paused);
        play->click();QTRY_VERIFY_WITH_TIMEOUT(pos->text()!=paused,3000);
        QTRY_COMPARE_WITH_TIMEOUT(play->text(),QString("Play"),15000);
        ui.findChild<QCheckBox *>("effectLoop")->setChecked(true);play->click();
        QTest::qWait(mix.pcm.size()/128+200);QCOMPARE(play->text(),QString("Pause"));
        play->click();ui.grab().save(QDir::tempPath()+"/effect-sound-layout.png");
        // A short effect ending between whole milliseconds must also finish.
        ui.findChild<QCheckBox *>("effectLoop")->setChecked(false);
        QImage frame(8,8,QImage::Format_RGBA8888);frame.fill(Qt::red);
        AttackVisual shortVisual;shortVisual.frames=SpriteAsset::fromImage("Short effect",frame);
        shortVisual.frames->frames[0].ticks=4;shortVisual.audio.enabled=true;
        AttackSound shortSound;shortSound.pcm=QByteArray(640,0);shortSound.name="Short clip";
        shortVisual.audio.sounds.append(shortSound);ui.setVisual(shortVisual);
        QTRY_VERIFY_WITH_TIMEOUT(play->isEnabled(),30000);
        int total=0;for(const auto &f:ui.renderedSequence().frames)total+=f.ticks;
        play->click();
        QTRY_COMPARE_WITH_TIMEOUT(play->text(),QString("Play"),10000);
        QCOMPARE(ui.findChild<QLabel *>("effectFramePosition")->text(),QString("Frame %1 / %1 · 30 fps").arg(total));
        ui.close();
    }
    void audioExportRoundTrip() {
        try {
            const auto tools=qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            QVERIFY(!tools.isEmpty());
            auto project=Project::fromRom(rom());project.loadAttacks();
            QTemporaryDir temp;QCOMPARE(rebuild(project,tools,temp.path()).image,rom().bytes());
            auto data=*project.attacks();auto a=data.entry(25);
            a.visual.audio.enabled=true;AttackSound sound;sound.anchor=159;sound.cue=175;sound.delay=9;sound.name="Petrify opening";
            a.visual.audio.sounds.append(sound);sound.anchor=-1;sound.delay=23;sound.cue=-1;sound.name="Imported tone";
            sound.pcm=QByteArray(6400,0);for(int i=0;i<3200;i++)qToLittleEndian<qint16>(i%32<16?12000:-12000,sound.pcm.data()+i*2);
            a.visual.audio.sounds.append(sound);data.set(25,a);
            AttackSound opening;opening.name="Edited opening";opening.cue=159;opening.anchor=159;opening.request=303;
            setSoundPartTime(rom(),opening,3,120);
            replaceSoundPart(rom(),opening,1,sound);
            a.visual.audio.sounds.append(opening);data.set(25,a);
            int copy=data.duplicate(25,"Independent sound copy");auto b=data.entry(copy);b.visual.audio.sounds[0].delay=18;
            setSoundPartTime(rom(),b.visual.audio.sounds[2],3,180);data.set(copy,b);
            QCOMPARE(data.entry(25).visual.audio.sounds[2].parts[0].toObject()["tick"].toInt(),120);
            project.setAttacks(data.json());project.saveArchive(temp.filePath("audio.lcproj"));
            auto saved=Project::fromRom(rom());saved.applyManifest(Project::readProject(temp.filePath("audio.lcproj")));saved.loadAttacks();
            QCOMPARE(saved.attacks()->json(),data.json());
            auto result=rebuild(saved,tools,temp.path());
            const auto out=qEnvironmentVariable("LORDLY_AUDIO_TEST_OUTPUT");QVERIFY(!out.isEmpty());QDir().mkpath(out);
            auto file=QDir(out).filePath("Ogre Battle 64 - Person of Lordly Caliber (USA).z64");exportRom(saved,result,file);
            auto exported=Rom::open(file);auto reopened=Project::fromRom(exported);reopened.loadAttacks();
            auto checksum=result.image;Rom::updateChecksum(checksum);QCOMPARE(checksum,result.image);
            QCOMPARE(reopened.attacks()->json(),data.json());
            QCOMPARE(rebuild(reopened,tools,temp.path()).image,result.image);
            QProcess startup;startup.start("node",{QFINDTESTDATA("attack-audio-startup-mips.cjs"),file,qEnvironmentVariable("LORDLY_TEST_ROM")});
            QVERIFY(startup.waitForFinished(60000));QVERIFY2(startup.exitCode()==0,startup.readAllStandardError().constData());
            qInfo().noquote()<<startup.readAllStandardOutput();
            QProcess clock;clock.start("node",{QFINDTESTDATA("attack-audio-clock-mips.cjs"),file,qEnvironmentVariable("LORDLY_TEST_ROM")});
            QVERIFY(clock.waitForFinished(60000));QVERIFY2(clock.exitCode()==0,clock.readAllStandardError().constData());
            qInfo().noquote()<<clock.readAllStandardOutput();
            const auto placement=AttackPlacement::read(exported);QVERIFY(placement);
            auto entry=placement->romOffset+AttackData::settingsOffset+25*32;
            auto wrapper=placement->romOffset+u32(exported.bytes(),entry+24)-placement->address;
            auto audio=wrapper+u32(exported.bytes(),wrapper+16);
            auto bank=audio+u32(exported.bytes(),audio+32+16+8);
            QCOMPARE(u32(exported.bytes(),bank+0x40),bank+256);
            QCOMPARE(u32(exported.bytes(),bank+0x44),quint32(sound.pcm.size()));
            QVERIFY(bank+256+sound.pcm.size()<=placement->romOffset+placement->size);
            qInfo()<<"Audio export candidate"<<file;
        } catch(const std::exception &e){QFAIL(e.what());}
    }
    void editedSounds() {
        try {
            auto source=rom();
            for(bool enemy:{false,true}) {
                EffectPlayer::Scene scene;scene.enemyCaster=enemy;scene.targetCount=1;scene.sourceHeight=scene.targetHeight=38;
                EffectPlayer original(source);original.start(105,scene);while(original.advance()){}
                const auto impact=*std::find_if(original.audioCues().begin(),original.audioCues().end(),[](auto c){return c.cue==160;});
                AttackVisual v;v.audio.enabled=true;AttackSound replacement;replacement.anchor=160;replacement.cue=175;replacement.delay=7;v.audio.sounds.append(replacement);
                EffectPlayer edited(source);edited.startVisual(v,105,scene);while(edited.advance()){}
                qInfo()<<"baseline"<<enemy<<rows(original.audioCues())<<original.tick()<<"edited"<<rows(edited.audioCues())<<edited.tick();
                for(auto i:original.impacts())qInfo()<<"baseline impact"<<i.tick;
                for(auto i:edited.impacts())qInfo()<<"edited impact"<<i.tick;
                QCOMPARE(edited.audioCues().size(),1);
                QCOMPARE(edited.audioCues()[0].request,enemy?281:280);
                QCOMPARE(edited.audioCues()[0].tick,impact.tick+7);
                QCOMPARE(edited.impacts().size(),original.impacts().size());
                for(int i=0;i<original.impacts().size();++i)QCOMPARE(edited.impacts()[i].tick,original.impacts()[i].tick);
                v.audio.sounds[0].anchor=-1;v.audio.sounds[0].delay=19;
                edited.startVisual(v,118,scene);while(edited.advance()){}
                QCOMPARE(edited.audioCues().size(),1);QCOMPARE(edited.audioCues()[0].tick,19);
                v.audio.sounds.clear();edited.startVisual(v,105,scene);while(edited.advance()){}QVERIFY(edited.audioCues().isEmpty());
            }
        } catch(const std::exception &e){QFAIL(e.what());}
    }
    void importedSounds() {
        try {
            QByteArray wav(44+6400,0);wav.replace(0,4,"RIFF");qToLittleEndian<quint32>(wav.size()-8,wav.data()+4);
            wav.replace(8,8,"WAVEfmt ");qToLittleEndian<quint32>(16,wav.data()+16);
            for(auto p:{qMakePair(20,1),qMakePair(22,1),qMakePair(32,2),qMakePair(34,16)})qToLittleEndian<quint16>(p.second,wav.data()+p.first);
            qToLittleEndian<quint32>(32000,wav.data()+24);qToLittleEndian<quint32>(64000,wav.data()+28);
            wav.replace(36,4,"data");qToLittleEndian<quint32>(6400,wav.data()+40);
            for(int i=0;i<3200;i++)qToLittleEndian<qint16>(i%32<16?12000:-12000,wav.data()+44+i*2);
            auto sound=AttackSound::importWav(wav,"Test tone");QCOMPARE(sound.pcm,wav.mid(44));
            auto invalid=wav;qToLittleEndian<quint32>(44100,invalid.data()+24);QVERIFY_THROWS_EXCEPTION(Error,AttackSound::importWav(invalid,"bad"));
            auto preview=renderImportedSoundPreview(rom(),sound);QCOMPARE(preview.voices,1);QVERIFY(!preview.limited);QVERIFY(preview.ticks<30);
            const auto isolated=renderImportedSoundPreview(rom(),sound,{},true);
            QCOMPARE(isolated.pcm,preview.pcm);QCOMPARE(isolated.parts.size(),1);
            QVERIFY(!isolated.parts[0].pcm.isEmpty());
            QVERIFY(std::any_of(preview.pcm.begin(),preview.pcm.end(),[](char c){return c!=0;}));
            AttackVisual v;v.audio.enabled=true;sound.delay=11;v.audio.sounds.append(sound);
            auto encoded=v.build(118,0x3000000);QCOMPARE(AttackVisual::read(encoded),v);QCOMPARE(AttackVisual::fromJson(v.json()),v);
            EffectPlayer p(rom());EffectPlayer::Scene scene;scene.targetCount=1;p.startVisual(v,118,scene);while(p.advance()){}
            QCOMPARE(p.audioCues().size(),1);QCOMPARE(p.audioCues()[0].tick,11);QCOMPARE(p.audioCues()[0].pcm,sound.pcm);
            QImage frame(8,8,QImage::Format_RGBA8888);frame.fill(Qt::red);v.frames=SpriteAsset::fromImage("Short visual",frame);v.frames->frames[0].ticks=2;
            p.startVisual(v,118,scene);while(p.advance()){}
            QCOMPARE(p.audioCues().size(),1);QVERIFY(!p.impacts().isEmpty());
            QCOMPARE(p.audioCues()[0].tick,p.impacts()[0].tick+11);
            auto damaged=encoded;auto at=u32(damaged,16);put32(damaged,at+32+8,0xfffffff0);QVERIFY_THROWS_EXCEPTION(Error,AttackVisual::read(damaged));
            QTemporaryDir temp;auto path=temp.filePath("tone.wav");atomicWrite(path,wav);
            auto project=Project::fromRom(rom());project.loadAttacks();AttackAudioEditor ui(&project,55,{});
            QTRY_VERIFY_WITH_TIMEOUT(ui.findChild<QPushButton *>("importAttackSound")->isEnabled(),30000);
            ui.setAudio({true,{}});ui.importWav(path);QCOMPARE(ui.audio().sounds[0].pcm,sound.pcm);
            auto table=ui.findChild<QTreeWidget *>("attackSoundRows");QVERIFY(table);QCOMPARE(table->topLevelItemCount(),1);
            qobject_cast<QDoubleSpinBox *>(table->itemWidget(table->topLevelItem(0),2))->setValue(0.9);QCOMPARE(ui.audio().sounds[0].delay,27);
            ui.show();QTest::qWait(100);ui.grab().save(QDir::tempPath()+"/audio-edit-dialog.png");
            ui.findChild<QPushButton *>("removeAttackSound")->click();QVERIFY(ui.audio().sounds.isEmpty());
            AttackAudioEditor parts(&project,25,{});parts.show();
            auto partRows=parts.findChild<QTreeWidget *>("attackSoundRows");
            QTRY_VERIFY_WITH_TIMEOUT(partRows->topLevelItemCount()==2 && partRows->topLevelItem(0)->childCount()==5,30000);
            partRows->setCurrentItem(partRows->topLevelItem(0)->child(2));
            parts.importWav(path,true);
            QCOMPARE(parts.audio().sounds.size(),2);QCOMPARE(parts.audio().sounds[0].parts.size(),1);
            const auto partEdit=parts.audio().sounds[0].parts[0].toObject();
            QCOMPARE(partEdit["index"].toInt(),2);QCOMPARE(partEdit["tick"].toInt(),-1);
            QCOMPARE(AttackSound::fromJson(partEdit["source"].toObject()).pcm,sound.pcm);
            QVERIFY(parts.audio().sounds[1].parts.isEmpty());
            AttackEffectEditor outer(&project,25,2);const auto authored=parts.audio();
            outer.findChild<QPushButton *>("editAttackSounds")->click();
            auto embedded=outer.findChild<AttackAudioEditor *>("attackAudioEditor");
            QVERIFY(embedded && !embedded->isWindow());
            embedded->setAudio(authored);
            QCOMPARE(outer.visual().audio,authored);
            outer.findChild<QPushButton *>("effectUndo")->click();QVERIFY(!outer.visual().audio.enabled);
            outer.findChild<QPushButton *>("effectRedo")->click();QCOMPARE(outer.visual().audio,authored);
            auto format=ui.findChild<QLabel *>("attackAudioImportFormat");QVERIFY(format->text().contains("32,000"));
        } catch(const std::exception &e){QFAIL(e.what());}
    }
    void initTestCase() {
        QFontDatabase::addApplicationFont("C:/Windows/Fonts/segoeui.ttf");
        applyEditorTheme(*qApp);
        if (qEnvironmentVariableIsEmpty("LORDLY_TEST_ROM"))
            QSKIP("Private original ROM required");
    }
    void originalRequests() {
        try {
            const auto source = rom();
            for (int effect : {105, 118})
                for (bool enemy : {false, true}) {
                    EffectPlayer player(source);
                    EffectPlayer::Scene scene;
                    scene.targetCount = 1;
                    scene.sourceHeight = scene.targetHeight = 38;
                    scene.enemyCaster = enemy;
                    player.start(effect, scene);
                    QTemporaryDir dir;
                    const auto memory = dir.filePath("initial.bin"),
                               report = dir.filePath("expected.json");
                    atomicWrite(memory, player.memory());
                    const auto initial = rows(player.audioCues());
                    while (player.advance()) {
                    }
                    QVERIFY(!player.audioCues().isEmpty());
                    const auto first = player.audioCues().first();
                    QCOMPARE(first.cue, effect == 105 ? 0x9f : 0xaf);
                    QCOMPARE(first.request,
                             effect == 105 ? (enemy ? 304 : 303) : (enemy ? 281 : 280));
                    if (effect == 105) {
                        QVERIFY(std::any_of(player.audioCues().begin(), player.audioCues().end(),
                                            [](const auto &c) { return c.cue == 0xa0; }));
                    }
                    atomicWrite(report,
                                QJsonDocument(QJsonObject{{"initial", initial},
                                                          {"ticks", player.tick()},
                                                          {"cues", rows(player.audioCues())}})
                                    .toJson());
                    QProcess proof;
                    proof.start("node", {QString::fromUtf8(LORDLY_SOURCE_DIR) +
                                             "/tests/audio-cues-mips.cjs",
                                         qEnvironmentVariable("LORDLY_TEST_ROM"), memory, report});
                    QVERIFY(proof.waitForFinished(120000));
                    QVERIFY2(
                        proof.exitCode() == 0,
                        (proof.readAllStandardOutput() + proof.readAllStandardError()).constData());
                    qInfo() << effect << enemy << player.tick() << rows(player.audioCues());
                }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void delayedAndImported() {
        try {
            const auto source = rom();
            EffectPlayer::Scene scene;
            scene.targetCount = 1;
            EffectPlayer a(source), b(source);
            AttackVisual original, delayed;
            delayed.delay = 17;
            a.startVisual(original, 105, scene);
            b.startVisual(delayed, 105, scene);
            while (a.advance()) {
            }
            while (b.advance()) {
            }
            QCOMPARE(a.audioCues().size(), b.audioCues().size());
            for (int i = 0; i < a.audioCues().size(); ++i) {
                QCOMPARE(b.audioCues()[i].request, a.audioCues()[i].request);
                QCOMPARE(b.audioCues()[i].tick, a.audioCues()[i].tick + 17);
            }
            QImage image(8, 8, QImage::Format_RGBA8888);
            image.fill(Qt::red);
            AttackVisual imported;
            imported.frames = SpriteAsset::fromImage("Silent frames", image);
            a.startVisual(imported, 105, scene);
            while (a.advance()) {
            }
            QVERIFY(a.audioCues().isEmpty());
            scene.strikeCount = 3;
            a.startVisual({}, 118, scene);
            while (a.advance()) {
            }
            QCOMPARE(a.audioCues().size(), 3);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void classMotion() {
        try {
            const auto source = rom();
            auto art = ActorArt::loadBody(source, 5, 5, 0, 0);
            auto descriptor = AnimationDescriptor::load(source, art.descriptorKey());
            auto poses = descriptor.poses();
            const auto token = art.poseRecord(0, 0).operands[0];
            poses.setProgram(
                0, PoseBank::encodeProgram({{17, QByteArray::fromHex("0010")},
                                            {1, QByteArray(1, token) + QByteArray(1, char(4))},
                                            {19, QByteArray::fromHex("0020")},
                                            {1, QByteArray(1, token) + QByteArray(1, char(2))},
                                            {18, QByteArray::fromHex("009f")},
                                            {0, {}}}));
            descriptor.setPoses(poses);
            const auto trace = tracePoseAudio(source, art.withDescriptor(descriptor), 0, 0);
            QCOMPARE(trace.cues.size(), 3);
            QCOMPARE(trace.cues[0].tick, 0);
            QCOMPARE(trace.cues[1].tick, 2);
            QCOMPARE(trace.cues[2].tick, 3);
            QCOMPARE(trace.cues[0].request, int(u16(source.bytes(), 0x212880 + 0x10 * 2)));
            QCOMPARE(trace.cues[1].context, 1);
            QCOMPARE(trace.cues[2].request, -1);
            QVERIFY(trace.cues[2].spatial);
            poses.setProgram(0, PoseBank::encodeProgram({{18, QByteArray::fromHex("009f")},
                                                         {17, QByteArray::fromHex("0010")},
                                                         {20, QByteArray::fromHex("00af")},
                                                         {19, QByteArray::fromHex("0020")},
                                                         {0, {}}}));
            descriptor.setPoses(poses);
            const auto ordered = tracePoseAudio(source, art.withDescriptor(descriptor), 0, 0);
            QCOMPARE(ordered.cues.size(), 4);
            QCOMPARE(ordered.cues[0].cue, 0x9f);
            QCOMPARE(ordered.cues[1].cue, 0x10);
            QCOMPARE(ordered.cues[2].cue, 0xaf);
            QCOMPARE(ordered.cues[3].cue, 0x20);
            for (const auto &cue : ordered.cues)
                QCOMPARE(cue.tick, 0);
            poses.setProgram(
                0, PoseBank::encodeProgram({{17, QByteArray::fromHex("0010")},
                                            {1, QByteArray(1, token) + QByteArray(1, char(4))},
                                            {4, QByteArray(1, 0)}}));
            descriptor.setPoses(poses);
            const auto loop = tracePoseAudio(source, art.withDescriptor(descriptor), 0, 0);
            QCOMPARE(loop.cues.size(), 1);
            QVERIFY(!loop.boundary.isEmpty());
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void effectEditor() {
        try {
            auto project = Project::fromRom(rom());
            project.loadAttacks();
            project.bodyAnimationData();
            const auto before = project.manifest();
            AttackEffectEditor dialog(&project, 25, 2);
            dialog.show();
            auto table = dialog.findChild<QTreeWidget *>("audioCueTable");
            QVERIFY(table);
            QTRY_VERIFY_WITH_TIMEOUT(table->topLevelItemCount() > 1, 45000);
            QVERIFY(table->topLevelItem(0)->text(1).contains("Gaze of Terror"));
            const int tick = table->topLevelItem(1)->data(0,Qt::UserRole+2).toInt();
            QTest::mouseClick(table->viewport(), Qt::LeftButton, {},
                              table->visualItemRect(table->topLevelItem(1)).center());
            QVERIFY(dialog.findChild<QLabel *>("audioCuePosition")
                        ->text()
                        .contains(QString("tick %1").arg(tick)));
            QCOMPARE(dialog.findChild<QPushButton *>("effectPlay")->text(), QString("Play"));
            QCOMPARE(project.manifest(), before);
            dialog.findChild<QPushButton *>("effectPreviewEnemy")->click();
            QTRY_VERIFY_WITH_TIMEOUT(table->topLevelItemCount() > 1, 45000);
            QVERIFY(table->topLevelItem(0)->text(2).contains("304"));
            dialog.findChild<QSlider *>("audioVolume")->setValue(0);
            QTRY_VERIFY_WITH_TIMEOUT(dialog.findChild<QPushButton *>("audioPlay")->isEnabled(),10000);
            dialog.findChild<QPushButton *>("audioPlay")->click();
            auto playback = dialog.findChild<QLabel *>("audioPlaybackStatus");
            QTRY_VERIFY_WITH_TIMEOUT(
                playback->text().startsWith("Playing") || playback->text() == "Finished", 10000);
            dialog.findChild<QPushButton *>("audioStop")->click();
            QCOMPARE(playback->text(), QString("Stopped"));
            dialog.findChild<QPushButton *>("audioPlay")->click();
            dialog.findChild<QPushButton *>("audioStop")->click();
            QTest::qWait(150);
            QCOMPARE(playback->text(), QString("Stopped"));
            QCOMPARE(project.manifest(), before);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void classEditor() {
        try {
            const auto source = rom();
            ActorPoseEditor editor(source);
            editor.selectPrivateSequence(5, 0, 0);
            editor.show();
            auto button = editor.findChild<QPushButton *>("actorSoundCues");
            QVERIFY(button && button->isVisible());
            bool opened = false;
            QTimer::singleShot(0, &editor, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                opened = dialog->findChild<QTreeWidget *>("audioCueTable") &&
                         dialog->findChild<QLabel *>("audioCueSummary");
                dialog->reject();
            });
            button->click();
            QVERIFY(opened);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void stereoPanFromCurrentRom() {
        const auto original = rom();
        AttackSound tone;
        tone.name = "Pan reference";
        tone.pcm.resize(6400);
        for (int i = 0; i < tone.pcm.size(); i += 2)
            qToLittleEndian<qint16>(12000, tone.pcm.data() + i);
        const auto baseline = renderImportedSoundPreview(original, tone, {}, true);
        QCOMPARE(baseline.voices, 1);
        QCOMPARE(baseline.parts.size(), 1);
        for (int muted : {0, 1}) {
            auto bytes = original.bytes();
            put16(bytes, 0x3a140 + 2 * (muted ? 63 : 64), 0);
            const auto preview = renderImportedSoundPreview(Rom::fromBytes(bytes), tone, {}, true);
            auto check = [muted](const QByteArray &actual, const QByteArray &expected) {
                QCOMPARE(actual.size(), expected.size());
                bool audible = false;
                for (int i = 0; i < actual.size(); i += 4) {
                    QCOMPARE(qFromLittleEndian<qint16>(actual.constData() + i + 2 * muted), qint16(0));
                    const int other = i + 2 * (1 - muted);
                    const auto sample = qFromLittleEndian<qint16>(actual.constData() + other);
                    QCOMPARE(sample, qFromLittleEndian<qint16>(expected.constData() + other));
                    audible |= sample != 0;
                }
                QVERIFY(audible);
            };
            QCOMPARE(preview.parts.size(), 1);
            check(preview.pcm, baseline.pcm);
            check(preview.parts.first().pcm, baseline.parts.first().pcm);
        }
    }
    void soundRendering() {
        try {
            const auto source = rom();
            const auto &bytes = source.bytes();
            QJsonArray hashes;
            for (int request : {303, 304, 305, 306, 280, 281, 11}) {
                QProcess proof;
                proof.start("node",
                            {QString::fromUtf8(LORDLY_SOURCE_DIR) + "/tests/sound-preview-mips.cjs",
                             qEnvironmentVariable("LORDLY_TEST_ROM"), QString::number(request)});
                QVERIFY(proof.waitForFinished(30000));
                QVERIFY2(proof.exitCode() == 0, proof.readAllStandardError().constData());
                const auto expected =
                    QJsonDocument::fromJson(proof.readAllStandardOutput()).object();
                const auto sound = renderSoundPreview(source, request);
                QCOMPARE(sound.ticks, expected["ticks"].toInt());
                QCOMPARE(sound.voices, expected["voices"].toInt());
                QCOMPARE(sound.limited, expected["limited"].toBool());
                QCOMPARE(sound.pcm.size(), sound.ticks * 32000 / 60 * 4);
                QVERIFY(
                    std::any_of(sound.pcm.begin(), sound.pcm.end(), [](char c) { return c != 0; }));
                hashes = expected["hashes"].toArray();
            }
            QCOMPARE(hashes.size(), 133);
            for (int i = 0; i < hashes.size(); ++i) {
                const quint32 base = 0x423ff0, table = base + u32(bytes, base + 0x2c),
                              wave = base + u32(bytes, table + i * 4);
                const auto start = 0x429cd0 + u32(bytes, wave), length = u32(bytes, wave + 4),
                           book = base + u32(bytes, wave + 16);
                const int order = u32(bytes, book), count = u32(bytes, book + 4);
                QVector<vadpcm_vector> coefficients(order * count);
                vadpcm_vector state{};
                for (int k = 0; k < coefficients.size(); ++k)
                    for (int j = 0; j < 8; ++j)
                        coefficients[k].v[j] = qint16(u16(bytes, book + 8 + (k * 8 + j) * 2));
                QVector<qint16> decoded(length / 9 * 16);
                QCOMPARE(vadpcm_decode(count, order, coefficients.constData(), &state, length / 9,
                                       decoded.data(), bytes.constData() + start),
                         kVADPCMErrNone);
                QByteArray pcm(decoded.size() * 2, 0);
                for (int j = 0; j < decoded.size(); ++j)
                    qToLittleEndian(decoded[j], pcm.data() + j * 2);
                QCOMPARE(QString::fromLatin1(
                             QCryptographicHash::hash(pcm, QCryptographicHash::Sha256).toHex()),
                         hashes[i].toString());
            }
            QVERIFY_THROWS_EXCEPTION(Error, renderSoundPreview(source, -1));
            QVERIFY_THROWS_EXCEPTION(Error, renderSoundPreview(source, 740));
            auto cancel = std::make_shared<std::atomic_bool>(true);
            QVERIFY(renderSoundPreview(source, 303, cancel).pcm.isEmpty());
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void soundBankCoverage() {
        const auto source = rom();
        QStringList failures;
        int loops = 0;
        for (int request = 0; request < 740; ++request) {
            try {
                const auto sound = renderSoundPreview(source, request);
                if (sound.pcm.size() != sound.ticks * 32000 / 60 * 4 || sound.ticks < 1 ||
                    sound.ticks > 900)
                    failures << QString("Request %1: invalid output length").arg(request);
                loops += sound.limited;
            } catch (const std::exception &e) {
                failures << QString("Request %1: %2").arg(request).arg(e.what());
            }
        }
        qInfo() << "740 public sound effects; bounded previews" << loops;
        QVERIFY2(failures.isEmpty(), failures.join('\n').toUtf8().constData());
    }
    void vadpcmEncoderRoundTrip() {
        QVector<qint16> pcm(22050); // 1 second at 22050 Hz
        for (int i = 0; i < pcm.size(); ++i) {
            const double t = double(i) / 22050.0;
            const double env = std::min(1.0, t * 20.0);
            const double s = env * (0.45 * std::sin(2.0 * 3.14159265 * 261.63 * t) +
                                    0.30 * std::sin(2.0 * 3.14159265 * 329.63 * t) +
                                    0.20 * std::sin(2.0 * 3.14159265 * 392.00 * t));
            pcm[i] = qint16(std::clamp(std::llround(s * 24000.0), -32768LL, 32767LL));
        }
        const auto enc = encodeVadpcmMono(pcm, true, 4096, 20480);
        QCOMPARE(enc.order, 2);
        QCOMPARE(enc.predictorCount, 4);
        QCOMPARE(enc.frames.size(), (enc.sampleCount / 16) * 9);
        QVERIFY(enc.hasLoop);
        QCOMPARE(enc.loopStart, 4096);
        QCOMPARE(enc.loopEnd, 20480);

        QVector<vadpcm_vector> book(enc.order * enc.predictorCount);
        for (int i = 0; i < book.size(); ++i)
            for (int j = 0; j < 8; ++j)
                book[i].v[j] = enc.codebook[i * 8 + j];
        QVector<qint16> dec(enc.sampleCount);
        vadpcm_vector state{};
        QCOMPARE(vadpcm_decode(enc.predictorCount, enc.order, book.constData(), &state,
                               size_t(enc.sampleCount / 16), dec.data(), enc.frames.constData()),
                 kVADPCMErrNone);
        double sigPow = 0.0, errPow = 0.0;
        for (int i = 0; i < pcm.size(); ++i) {
            const double s = pcm[i];
            const double e = double(dec[i]) - s;
            sigPow += s * s;
            errPow += e * e;
        }
        const double snrDb = 10.0 * std::log10(sigPow / std::max(1.0, errPow));
        qInfo() << "VADPCM round-trip SNR (dB):" << snrDb;
        QVERIFY2(snrDb >= 32.0, qPrintable(QString("VADPCM SNR too low: %1 dB").arg(snrDb)));
        // Verify captured loop state matches the 16 decoded samples right before loopStart.
        for (int i = 0; i < 16; ++i)
            QCOMPARE(enc.loopState[i], dec[enc.loopStart - 16 + i]);
    }
    void midiCompilerAndPlayback() { try {
        // Synthesize a minimal Type 1 MIDI file with tempo + 2 channels (melody + bass).
        auto makeTestMidi = []() -> QByteArray {
            QByteArray trk0;
            // Tempo = 120 BPM (500000 us/quarter = 0x07A120)
            trk0.append("\x00\xFF\x51\x03\x07\xA1\x20", 7);
            trk0.append("\x00\xFF\x2F\x00", 4);

            QByteArray trk1;
            trk1.append("\x00\xC0\x30", 3); // Ch 0 -> GM 48 (Strings)
            trk1.append("\x00\xC1\x21", 3); // Ch 1 -> GM 33 (Bass)
            const int melody[] = {60, 64, 67, 72};
            for (int n : melody) {
                trk1.append(char(0x00));
                trk1.append(char(0x90));
                trk1.append(char(n));
                trk1.append(char(100));
                trk1.append(char(0x00));
                trk1.append(char(0x91));
                trk1.append(char(n - 12));
                trk1.append(char(90));
                trk1.append(char(0x60)); // delta 96 ticks (half beat at ppqn=192)
                trk1.append(char(0x80));
                trk1.append(char(n));
                trk1.append(char(0x00));
                trk1.append(char(0x00));
                trk1.append(char(0x81));
                trk1.append(char(n - 12));
                trk1.append(char(0x00));
            }
            trk1.append("\x00\xFF\x2F\x00", 4);

            auto wrapTrack = [](const QByteArray &body) {
                QByteArray out("MTrk", 4);
                char len[4];
                qToBigEndian<quint32>(quint32(body.size()), len);
                out.append(len, 4);
                out.append(body);
                return out;
            };
            QByteArray mid("MThd", 4);
            const char hdr[] = {0, 0, 0, 6, 0, 1, 0, 2, 0, char(192)};
            mid.append(hdr, sizeof(hdr));
            mid.append(wrapTrack(trk0));
            mid.append(wrapTrack(trk1));
            return mid;
        };

        const QByteArray mid = makeTestMidi();
        const auto channels = inspectMidiChannels(mid);
        QCOMPARE(channels.size(), 2);
        QCOMPARE(channels[0].ob64Instrument, 79); // GM 48 (String Ensemble 1) -> 11-zone Orchestral Strings, NEVER Choir 105!
        QCOMPARE(channels[1].ob64Instrument, 12); // GM 33 (Electric Bass) -> Punchy Bass (12, 13)
        // Verify GM Strings vs Choir & Brass defaults against ear-verified OB64 bgmBank.
        QCOMPARE(defaultOb64InstrumentForGm(48), 79);  // String Ensemble 1 -> Strings
        QCOMPARE(defaultOb64InstrumentForGm(51), 79);  // SynthStrings 2 -> Strings (NOT Choir 105!)
        QCOMPARE(defaultOb64InstrumentForGm(52), 105); // Choir Aahs -> Operatic Choir "AAH"
        QCOMPARE(defaultOb64InstrumentForGm(53), 109); // Voice Oohs -> Soft Choir "OOH"
        QCOMPARE(defaultOb64InstrumentForGm(32), 48);  // Acoustic Bass -> Contrabass
        QCOMPARE(defaultOb64InstrumentForGm(18), 50);  // Rock Organ -> Pipe Organ
        QCOMPARE(defaultOb64InstrumentForGm(56), 114); // Trumpet -> Fanfare Trumpet
        QCOMPARE(defaultOb64InstrumentForGm(61), 69);  // Brass Section -> Fanfare Brass
        QCOMPARE(ob64InstrumentCatalog().size(), 124);
        const auto compiled = compileMidiToLibmus(mid);
        QVERIFY(compiled.libmusSong.size() >= 64);
        QCOMPARE(u32(compiled.libmusSong, 0), 0x00000215U);
        QCOMPARE(compiled.initialBpm, 120);
        QCOMPARE(compiled.durationMs, 1000); // 4 half-beats at 120 BPM = 1.000s (48 PPQN)

        // Verify global + per-channel mix tweaks (tempo, transpose, volume, pan, mute, autoZone).
        MidiCompileOptions tweaked;
        tweaked.tempoPercent = 150;
        tweaked.globalTranspose = 2;
        tweaked.normalizeQuiet = false;
        tweaked.channelTweaks[0] = {69, true, 135, 12, 32, false};
        tweaked.channelTweaks[1] = {-1, false, 80, -12, 96, false};
        const auto tweakedRes = compileMidiToLibmus(mid, tweaked);
        QCOMPARE(tweakedRes.initialBpm, 180);
        QVERIFY(std::abs(tweakedRes.durationMs - 667) <= 5);
        QCOMPARE(tweakedRes.channels[0].ob64Instrument, 69);
        QCOMPARE(MidiCompileOptions::fromJson(tweaked.json()), tweaked);

        // Muting all channels must produce a valid silent libmus song instead of throwing.
        MidiCompileOptions allMuted;
        allMuted.channelTweaks[0].muted = true;
        allMuted.channelTweaks[1].muted = true;
        const auto mutedRes = compileMidiToLibmus(mid, allMuted);
        QCOMPARE(u32(mutedRes.libmusSong, 0), 0x00000215U);
        QVERIFY(!mutedRes.warnings.isEmpty());

        // Verify non-destructive MIDI source + tweak persistence in .lcproject without bloating ROM.
        {
            const auto source = rom();
            auto p = Project::fromRom(source);
            p.loadCustomMusic();
            auto cm = *p.customMusic();
            cm.setTrack(CustomMusicLibrary::importCompiledMidi(
                67, "Tweaked MIDI", tweakedRes.libmusSong, tweakedRes.durationMs, true, 110, mid,
                tweaked.json()));
            p.setCustomMusic(cm.json());
            QTemporaryDir dir;
            const QString arcPath = dir.filePath("midi_tweaks.lcproject");
            p.saveArchive(arcPath);
            auto reloaded = Project::fromRom(source);
            reloaded.applyManifest(Project::readProject(arcPath));
            reloaded.loadCustomMusic();
            const auto *e = reloaded.customMusic()->track(67);
            QVERIFY(e && e->hasMidiSource());
            QCOMPARE(e->midiSource, mid);
            QCOMPARE(MidiCompileOptions::fromJson(e->midiTweaks), tweaked);
            // appendToRom writes only compiled libmus payload + table, never midiSource bytes!
            QByteArray fakeImg(0x2800000, char(0));
            const auto layout = reloaded.customMusic()->appendToRom(fakeImg);
            QVERIFY(layout.totalSpanBytes < quint32(2048 + tweakedRes.libmusSong.size() + 64));
        }

        // Verify MIDI Mix Studio dialog UI: live compile, Solo preview-only isolation, Reset, screenshot.
        {
            const auto source = rom();
            auto p = Project::fromRom(source);
            p.loadCustomMusic();
            MidiMixStudioDialog dlg(&p, -1, mid, "Hero Theme");
            dlg.show();
            QCoreApplication::processEvents();
            QVERIFY(dlg.compileValid());
            auto *table = dlg.findChild<QTableWidget *>("midiStudioChannelTable");
            QVERIFY(table && table->rowCount() == 2);
            auto *tempoSpin = dlg.findChild<QSpinBox *>("midiStudioTempo");
            auto *vol0 = dlg.findChild<QSpinBox *>("midiStudioVol_0");
            auto *shift0 = dlg.findChild<QSpinBox *>("midiStudioShift_0");
            auto *solo0 = dlg.findChild<QCheckBox *>("midiStudioSolo_0");
            auto *mute1 = dlg.findChild<QCheckBox *>("midiStudioMute_1");
            QVERIFY(tempoSpin && vol0 && shift0 && solo0 && mute1);
            tempoSpin->setValue(125);
            vol0->setValue(130);
            shift0->setValue(12);
            solo0->setChecked(true);
            QCoreApplication::processEvents();
            // Solo is preview-only: saved compileOptions must NOT mute channel 1!
            const auto savedOpts = dlg.compileOptions();
            QCOMPARE(savedOpts.tempoPercent, 125);
            QCOMPARE(savedOpts.channelTweaks.value(0).volumePercent, 130);
            QCOMPARE(savedOpts.channelTweaks.value(0).transposeSemitones, 12);
            QVERIFY(!savedOpts.channelTweaks.value(1).muted);
            // Explicit Mute IS persisted into saved compileOptions.
            mute1->setChecked(true);
            QVERIFY(dlg.compileOptions().channelTweaks.value(1).muted);
            dlg.grab().save(QDir::tempPath() + "/midi-mix-studio.png");
            // Reset restores all tweaks to defaults cleanly.
            dlg.findChild<QPushButton *>("midiStudioReset")->click();
            QCOMPARE(dlg.compileOptions().tempoPercent, 100);
            QVERIFY(dlg.compileOptions().channelTweaks.isEmpty());
        }

        const auto source = rom();
        CustomMusicLibrary lib;
        lib.setTrack(CustomMusicLibrary::importCompiledMidi(
            67, "Test MIDI", compiled.libmusSong, compiled.durationMs, true, 100));
        LibmusAudioSession session(source, &lib);
        session.playSong(67, 0);
        QCOMPARE(session.currentSongId(), 67);
        // 48-PPQN tempo regression guard: a 1.0s song must loop within 1.25s (75 frames),
        // not 2.0s (which happened under the old 96-PPQN half-speed bug).
        const QByteArray pcmFirst = session.stepTicks(75);
        QVERIFY(!pcmFirst.isEmpty());
        QVERIFY2(session.songLoopHits() >= 1,
                 qPrintable(QString("Expected loop within 1.25s at 48 PPQN, got %1 loops")
                                .arg(session.songLoopHits())));
        const QByteArray pcmRest = session.stepTicks(105); // total 3.0 seconds
        const QByteArray pcm = pcmFirst + pcmRest;
        int peak = 0;
        const auto *samples = reinterpret_cast<const qint16 *>(pcm.constData());
        for (qsizetype i = 0; i < pcm.size() / 2; ++i)
            peak = std::max(peak, std::abs(int(qFromLittleEndian<qint16>(samples[i]))));
        qInfo() << "Compiled MIDI playback peak sample:" << peak << "loops:" << session.songLoopHits();
        QVERIFY2(peak > 500, "Compiled MIDI song produced silence");
        QVERIFY2(session.songLoopHits() >= 2,
                 qPrintable(QString("Expected >=2 loops in 3.0s for 1.0s song, got %1")
                                .arg(session.songLoopHits())));

        // Verify high-register auto-zoning (MIDI 84 on Strings stays audible, never muted by +12 ceiling)
        // and GBA program-127 percussion kit on non-Ch9 produces audio.
        QByteArray trkHi;
        trkHi.append("\x00\xFF\x51\x03\x07\xA1\x20", 7);
        trkHi.append("\x00\xC0\x28", 3); // Ch 0 -> Violin (40)
        trkHi.append("\x00\xC4\x7F", 3); // Ch 4 -> GBA Percussion (127)
        trkHi.append("\x00\x90\x54\x64", 4); // MIDI 84 (C6)
        trkHi.append("\x00\x94\x24\x64", 4); // Kick (36)
        trkHi.append("\x30\x80\x54\x00", 4);
        trkHi.append("\x00\x84\x24\x00", 4);
        trkHi.append("\x00\x94\x26\x64", 4); // Snare (38)
        trkHi.append("\x30\x84\x26\x00", 4);
        trkHi.append("\x00\xFF\x2F\x00", 4);
        QByteArray hiMid("MThd", 4);
        const char hiHdr[] = {0, 0, 0, 6, 0, 0, 0, 1, 0, char(48)};
        hiMid.append(hiHdr, sizeof(hiHdr));
        hiMid.append("MTrk", 4);
        char hiLen[4];
        qToBigEndian<quint32>(quint32(trkHi.size()), hiLen);
        hiMid.append(hiLen, 4);
        hiMid.append(trkHi);
        const auto hiCompiled = compileMidiToLibmus(hiMid);
        QCOMPARE(hiCompiled.channels.size(), 2);
        QCOMPARE(hiCompiled.channels[1].ob64Instrument, 74); // GBA prog 127 -> Percussion Kit
        lib.setTrack(CustomMusicLibrary::importCompiledMidi(
            68, "High + GBA Drum", hiCompiled.libmusSong, hiCompiled.durationMs, false, 100));
        session.playSong(68, 0);
        const QByteArray hiPcm = session.stepTicks(60);
        int hiPeak = 0;
        const auto *hiSamples = reinterpret_cast<const qint16 *>(hiPcm.constData());
        for (qsizetype i = 0; i < hiPcm.size() / 2; ++i)
            hiPeak = std::max(hiPeak, std::abs(int(qFromLittleEndian<qint16>(hiSamples[i]))));
        QVERIFY2(hiPeak > 500, "High-register auto-zoned MIDI + GBA percussion produced silence");
    } catch (const std::exception &e) {
        QFAIL(e.what());
    } }
    void wavExportLoopingAndOneShot() {
        const auto source = rom();
        // 1. One-shot retail track 52 (Intro Logo Chime).
        WavExportOptions opt1;
        opt1.sampleRate = 32000;
        opt1.loops = 2;
        opt1.fadeSeconds = 2;
        const auto logo = renderTrackToWav(source, 52, opt1);
        QVERIFY(!logo.looped);
        QVERIFY(logo.durationMs > 500 && logo.durationMs < 20000);
        QCOMPARE(logo.wavBytes.mid(0, 4), QByteArray("RIFF"));
        QCOMPARE(logo.wavBytes.mid(8, 4), QByteArray("WAVE"));
        QCOMPARE(qFromLittleEndian<quint16>(logo.wavBytes.constData() + 20), quint16(1));
        QCOMPARE(qFromLittleEndian<quint16>(logo.wavBytes.constData() + 22), quint16(2));
        QCOMPARE(qFromLittleEndian<quint32>(logo.wavBytes.constData() + 24), quint32(32000));
        QCOMPARE(qFromLittleEndian<quint16>(logo.wavBytes.constData() + 34), quint16(16));

        // 2. Looping retail track 2 (Class Introduction, short loop) resampled to 44100 Hz.
        WavExportOptions opt2;
        opt2.sampleRate = 44100;
        opt2.loops = 1;
        opt2.fadeSeconds = 2;
        opt2.maxSeconds = 90;
        const auto looped = renderTrackToWav(source, 2, opt2);
        QCOMPARE(qFromLittleEndian<quint32>(looped.wavBytes.constData() + 24), quint32(44100));
        QVERIFY(looped.durationMs > 4000);
        // Verify tail fades cleanly to near-zero.
        const auto *tail = reinterpret_cast<const qint16 *>(looped.wavBytes.constData() + looped.wavBytes.size() - 64);
        int tailPeak = 0;
        for (int i = 0; i < 32; ++i)
            tailPeak = std::max(tailPeak, std::abs(int(qFromLittleEndian<qint16>(tail[i]))));
        qInfo() << "WAV export Track 52 ms:" << logo.durationMs << "Track 2 ms:" << looped.durationMs
                << "looped:" << looped.looped << "tailPeak:" << tailPeak;
        QVERIFY2(tailPeak < 400, qPrintable(QString("Fade tail too loud: %1").arg(tailPeak)));
    }
    void customMusicAnd20Situations4MbExport() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        const auto toolsPath = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (path.isEmpty() || toolsPath.isEmpty())
            QSKIP("Private ROM and N64 toolchain required");
        try {
            const auto source = Rom::open(path);
            auto project = Project::fromRom(source);
            project.loadTools();
            project.loadCustomMusic();

            // Build a 1-second stereo WAV test track for LCBGM1 cartridge streaming.
            QByteArray pcm32k(32000 * 4, 0);
            for (int i = 0; i < 32000; ++i) {
                const double t = double(i) / 32000.0;
                const qint16 l = qint16(std::llround(std::sin(2.0 * 3.14159265 * 440.0 * t) * 18000.0));
                const qint16 r = qint16(std::llround(std::sin(2.0 * 3.14159265 * 554.37 * t) * 18000.0));
                qToLittleEndian<qint16>(l, pcm32k.data() + i * 4);
                qToLittleEndian<qint16>(r, pcm32k.data() + i * 4 + 2);
            }
            const QByteArray wavBytes = encodeWavPcm16Stereo(pcm32k, 32000);

            auto cm = *project.customMusic();
            cm.setTrack(CustomMusicLibrary::importWav(66, "Custom Theme", wavBytes, 22050, true, true, 0, 1000, 100));
            cm.setTrack(CustomMusicLibrary::importWav(0, "Custom Title", wavBytes, 16000, false, true, 0, 1000, 95));
            project.setCustomMusic(cm.json());

            // Audition custom LCBGM1 track in LibmusAudioSession and verify stereo signal + hardware loop.
            {
                LibmusAudioSession sess(source, &*project.customMusic());
                sess.playSong(66, 0);
                QCOMPARE(sess.currentSongId(), 66);
                const QByteArray played = sess.stepTicks(150); // 2.5 seconds -> >2 loops of 1s sample
                int peakL = 0, peakR = 0;
                const auto *s = reinterpret_cast<const qint16 *>(played.constData());
                for (qsizetype i = 0; i + 1 < played.size() / 2; i += 2) {
                    peakL = std::max(peakL, std::abs(int(qFromLittleEndian<qint16>(s[i]))));
                    peakR = std::max(peakR, std::abs(int(qFromLittleEndian<qint16>(s[i + 1]))));
                }
                qInfo() << "LCBGM1 stream audition peak L/R:" << peakL << peakR << "loops:" << sess.songLoopHits();
                QVERIFY(peakL > 2000 && peakR > 2000);
                QVERIFY(sess.songLoopHits() >= 1);
            }

            // Override global situations + battle music pointing at custom slot 66 & retail slots.
            auto toolsJson = project.tools()->json();
            auto battle = toolsJson["battleBgm"].toObject();
            battle["normal"] = 66;
            toolsJson["battleBgm"] = battle;
            toolsJson["situationBgm"] = QJsonObject{
                {"introLogo", 52},
                {"titleScreen", 66},
                {"prologue", 53},
                {"newGameMenu", 3},
                {"saveLoadMenu", 4},
                {"worldMap", 17},
                {"organizeAndReport", 7},
                {"shopAndChurch", 19},
                {"classDemo", 2},
                {"chapterCard", 16},
                {"stageVictory", 33},
                {"stageDefeat", 11},
                {"battleVictory", 10},
                {"battleDefeat", 32}};
            toolsJson["hardwareTarget"] = "4mb";
            project.setTools(toolsJson);

            // Must fit in Stock 4 MiB with zero Expansion Pak requirements!
            QVERIFY(project.expansionPakRequirements().isEmpty());

            // Test .lcproject archive media externalization round-trip.
            QTemporaryDir work;
            const QString archivePath = work.filePath("audio_test.lcproject");
            project.saveArchive(archivePath);
            auto fromArc = Project::fromRom(source);
            fromArc.applyManifest(Project::readProject(archivePath));
            fromArc.loadCustomMusic();
            fromArc.loadTools();
            QCOMPARE(fromArc.customMusic()->json(), project.customMusic()->json());
            QCOMPARE(fromArc.tools()->situationBgm(), project.tools()->situationBgm());

            // Full 4 MiB shiftable ROM rebuild + reopen verification!
            const auto built = rebuild(project, toolsPath, work.path());
            QVERIFY(built.linkedLayout.has_value());
            QVERIFY(built.linkedLayout->overflow.ramBase < 0x80400000U); // Strictly in 4 MiB RAM!
            auto reopened = Project::fromRom(Rom::fromBytes(built.image));
            reopened.loadTools();
            reopened.loadCustomMusic();
            QCOMPARE(reopened.tools()->situationBgm(), project.tools()->situationBgm());
            QCOMPARE(reopened.tools()->battleBgm(), project.tools()->battleBgm());
            QCOMPARE(reopened.customMusic()->json(), project.customMusic()->json());
            qInfo() << "Verified 4 MiB custom music + 20 situations export & reopen cleanly. ROM bytes:"
                    << built.image.size();
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
};
QTEST_MAIN(AudioCuesTests)
#include "audio_cues_tests.moc"
