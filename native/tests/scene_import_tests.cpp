#include "engine/dialogues.h"
#include "engine/project.h"
#include "engine/rom.h"
#include "engine/scene_events.h"
#include "engine/scene_import.h"
#include "engine/scene_programs.h"
#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QTemporaryDir>
#include <QtTest>

using namespace lordly;
class SceneImportTests : public QObject {
    Q_OBJECT
    static QJsonObject browserScenes() {
        return {{"format", "ob64-cutscene-project"}, {"schemaVersion", 2},
                {"sourceRevision", "us-rev0"}, {"scenes", QJsonArray{}}};
    }
    static QJsonObject browserPatch() {
        return {{"format", "ob64-patch"}, {"version", 36},
                {"patches", QJsonObject{{"cutscenes", browserScenes()}}}};
    }

  private slots:
    void rejectsUnconvertedScenes() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadScenePrograms();
        auto scenes = *project.scenePrograms();
        scenes.renameScene(scenes.original().selectors()[91], "Saved scene");
        project.setScenePrograms(scenes.json());
        const auto before = project.manifest();
        for (const auto &object : {browserScenes(), browserPatch()}) {
            try {
                project.importLegacy(object);
                QFAIL("Unconverted scene JSON was accepted");
            } catch (const Error &error) {
                QVERIFY(QByteArray(error.what()).contains("Unconverted browser scenes"));
            }
            QCOMPARE(project.manifest(), before);
        }
        auto saved = before;
        saved["legacyImport"] = browserPatch();
        QVERIFY_THROWS_EXCEPTION(Error, project.applyManifest(saved));
        saved["legacySceneImportVersion"] = 1;
        QVERIFY_THROWS_EXCEPTION(Error, project.applyManifest(saved));
        QCOMPARE(project.manifest(), before);
    }
    void nativeSceneArchive_data() {
        QTest::addColumn<bool>("converted");
        QTest::newRow("native") << false;
        QTest::newRow("previously-converted") << true;
    }
    void nativeSceneArchive() {
        QFETCH(bool, converted);
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        const auto rom = Rom::open(path);
        auto scenes = ScenePrograms::load(rom);
        auto events = SceneEvents::load(rom);
        auto lines = Dialogues::load(rom);
        const QString site = "event-director:1:b0032";
        const auto source = scenes.original().selectors()[events.target(site)];
        const auto copy = scenes.createScene("Saved scene", source, false);
        const int selector = scenes.resource(copy).selectors.first();
        events.bind(site, selector, scenes);
        lines.setEntry(Dialogues::Table::Primary, 0, 0, "Saved dialogue@s");
        auto project = Project::fromRom(rom);
        project.setScenePrograms(scenes.json());
        project.setSceneEvents(events.json());
        project.setDialogues(lines.json());
        if (converted) {
            auto manifest = project.manifest();
            manifest["legacySceneImportVersion"] = 1;
            auto retained = browserPatch();
            // The retained source must never overwrite or recompile the native models.
            retained["patches"] = QJsonObject{{"cutscenes", QJsonObject{{"obsolete", true}}}};
            manifest["legacyImport"] = retained;
            project.applyManifest(manifest);
        }
        QTemporaryDir work;
        QVERIFY(work.isValid());
        const auto file = work.filePath("scenes.lcproject");
        project.saveArchive(file);
        auto reopened = Project::fromRom(rom);
        reopened.applyManifest(Project::readProject(file));
        QVERIFY(reopened.scenePrograms() && reopened.sceneEvents() && reopened.dialogues());
        QCOMPARE(reopened.scenePrograms()->json(), scenes.json());
        QCOMPARE(reopened.scenePrograms()->program(copy).source, scenes.program(source).source);
        QCOMPARE(reopened.sceneEvents()->target(site), selector);
        QCOMPARE(reopened.dialogues()->json(), lines.json());
        QVERIFY(reopened.pendingLegacySections().isEmpty());
        if (converted) {
            reopened.setDialogues(Dialogues::load(rom).json());
            reopened.setSceneEvents(SceneEvents::load(rom).json());
            reopened.setScenePrograms(ScenePrograms::load(rom).json());
            project.applyManifest(reopened.manifest());
            QVERIFY(!project.scenePrograms()->modified());
            QVERIFY(!project.sceneEvents()->modified());
            QVERIFY(!project.dialogues()->modified());
        }
    }
    void clearNativeContent() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        const auto scenes = ScenePrograms::load(Rom::open(path));
        for (const auto &resource : scenes.original().entries()) {
            const auto &program = resource.program;
            if (program.resourceClass() != 5 || !scenes.canCreateBlank(resource.key)) continue;
            QCOMPARE(wipeSceneProgram(program).source, program.source.first(72) + program.source.last(20));
            return;
        }
        QFAIL("No supported room found");
    }
};
QTEST_GUILESS_MAIN(SceneImportTests)
#include "scene_import_tests.moc"
