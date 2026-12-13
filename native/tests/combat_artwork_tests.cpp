#include "engine/actor_art.h"
#include "engine/combat_artwork.h"
#include "engine/project.h"
#include "rebuild/compiler.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>
using namespace lordly;
class CombatArtworkTests : public QObject {
    Q_OBJECT
    static SpritePixels changed(CombatArtwork &art, const QString &id, int child, int delta = 1) {
        auto pixels = art.pixels(id, child);
        pixels.color[0] = char(u8(pixels.color, 0) + delta);
        if (!pixels.alpha.isEmpty())
            pixels.alpha[0] =
                char((u8(pixels.alpha, 0) + delta) & (art.original(id).alphaFormat() ? 255 : 15));
        return pixels;
    }
  private slots:
    void composedPreviewPixels() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
            if (path.isEmpty())
                QSKIP("Private ROM required");
            const auto rom = Rom::open(path);
            auto artwork = CombatArtwork::load(rom);
            const auto body = ActorArt::loadBody(rom, 1, 1, 0, 0);
            const auto appearance = body.defaultAppearance(rom);
            const auto before = body.bodyFrame(rom, 0, appearance);
            QVERIFY(!before.isEmpty());
            const auto selected = body.bodyLayers(rom, 0, appearance).first();
            const auto id = CombatArtwork::identity(body.descriptorKey(), selected.metadata.art);
            const auto sprite = artwork.original(id);
            const int child = selected.child < sprite.children().size() ? selected.child : 0;
            auto pixels = artwork.pixels(id, child);
            QVERIFY(!pixels.alpha.isEmpty());
            pixels.alpha.fill(0);
            artwork.setPixels(id, child, pixels);
            const auto edits = artwork.previewEdits();
            QCOMPARE(edits.size(), 1);
            const auto after =
                body.bodyFrame(rom, 0, appearance, 0, edits.value(body.descriptorKey()));
            QCOMPARE(after.size(), before.size());
            QVERIFY(after.first().pixels.image.rgba != before.first().pixels.image.rgba);
            for (int i = 0; i < after.size(); ++i) {
                QCOMPARE(after[i].metadata.art, before[i].metadata.art);
                QCOMPARE(after[i].metadata.origin, before[i].metadata.origin);
                if (after[i].metadata.art != selected.metadata.art)
                    QCOMPARE(after[i].pixels.image.rgba, before[i].pixels.image.rgba);
            }
            const auto direct = ActorArt::loadDirect(rom, body.bodyHandle());
            QCOMPARE(direct.frame(rom, 0, child, 0, {}, edits.value(body.descriptorKey()))
                         .first()
                         .pixels.image.rgba,
                     after.first().pixels.image.rgba);
            QCOMPARE(body.bodyFrame(rom, 0, appearance).first().pixels.image.rgba,
                     before.first().pixels.image.rgba);
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
    void exportPersistenceAndSharing() {
        try {
            const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                       tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            if (path.isEmpty() || tools.isEmpty())
                QSKIP("Private ROM/compiler required");
            const auto rom = Rom::open(path);
            auto project = Project::fromRom(rom);
            project.loadCombatArtwork();
            const auto original = *project.combatArtwork();
            auto art = original;
            const auto id = CombatArtwork::identity(0x3bac1c, 0);
            const auto source = original.original(id);
            const auto edit = changed(art, id, 0, 5);
            art.setPixels(id, 0, edit);
            project.setCombatArtwork(art.json());
            QString shared;
            for (const auto &row : original.bindings())
                if (row.id != id && row.resourceKey == original.binding(id).resourceKey) {
                    shared = row.id;
                    break;
                }
            QVERIFY(!shared.isEmpty());
            QTemporaryDir work;
            project.saveFolder(work.filePath("folder"));
            project.saveArchive(work.filePath("project.lcpack"));
            for (const auto &file : {work.filePath("folder"), work.filePath("project.lcpack")}) {
                auto loaded = Project::fromRom(rom);
                loaded.applyManifest(Project::readProject(file));
                QCOMPARE(loaded.combatArtwork()->json(), art.json());
            }
            // Import current and original single-child browser records, then persist a reset.
            QJsonObject entry{
                {"animation", "soldier-thrust"},
                {"artId", 0},
                {"resourceKey", QString("0x%1")
                                    .arg(original.binding(id).resourceKey, 8, 16, QChar('0'))
                                    .toUpper()
                                    .replace("0X", "0x")},
                {"width", source.width()},
                {"height", source.height()},
                {"childOrdinal", 0},
                {"ci8IndicesBase64", QString::fromLatin1(edit.color.toBase64())},
                {"i4IntensityBase64", QString::fromLatin1(edit.alpha.toBase64())}};
            const QJsonObject legacy{
                {"format", "ob64-patch"},
                {"version", 36},
                {"patches",
                 QJsonObject{{"art", QJsonObject{{"schemaVersion", 5},
                                                 {"animations",
                                                  QJsonObject{{"soldier-thrust:0", entry}}}}}}}};
            auto imported = Project::fromRom(rom);
            imported.importLegacy(legacy);
            QCOMPARE(imported.combatArtwork()->json(), art.json());
            QVERIFY(!imported.pendingLegacySections().contains("art.animations"));
            imported.setCombatArtwork(original.json());
            auto reset = Project::fromRom(rom);
            reset.applyManifest(imported.manifest());
            QVERIFY(!reset.combatArtwork()->modified());
            const auto built = rebuild(project, tools, work.path());
            QTemporaryDir candidates(
                QFileInfo(path).dir().filePath("Test ROMs/native-combat-art-XXXXXX"));
            QVERIFY(candidates.isValid());
            candidates.setAutoRemove(false);
            const auto candidate = candidates.filePath(QFileInfo(path).fileName());
            exportRom(project, built, candidate);
            qInfo().noquote() << "Combat candidate:" << candidate;
            const auto actualRom = Rom::open(candidate);
            const auto actual = CombatArtwork::load(actualRom);
            QCOMPARE(actual.original(id).source(), art.current(id).source());
            QCOMPARE(actual.original(shared).source(), original.original(shared).source());
            QCOMPARE(actual.binding(shared).resourceKey, original.binding(shared).resourceKey);
            QVERIFY(actual.binding(id).resourceKey != original.binding(id).resourceKey);
            auto restored = built.image.left(rom.bytes().size());
            restored.replace(0x10, 8, rom.bytes().mid(0x10, 8));
            restored.replace(
                CombatArtwork::descriptorOffset, CombatArtwork::descriptorSize,
                rom.bytes().mid(CombatArtwork::descriptorOffset, CombatArtwork::descriptorSize));
            put32(restored, original.binding(id).memberOffset, original.binding(id).resourceKey);
            QCOMPARE(restored, rom.bytes());
            auto checksum = built.image;
            Rom::updateChecksum(checksum);
            QCOMPARE(checksum, built.image);
            QCOMPARE(rebuild(Project::fromRom(actualRom), tools, work.path()).image, built.image);
            // Grow owned data at the tail, then grow again around another export owner's
            // allocation.
            auto again = Project::fromRom(actualRom);
            again.loadCombatArtwork();
            auto next = *again.combatArtwork();
            next.setPixels(shared, 0, changed(next, shared, 0, 9));
            again.setCombatArtwork(next.json());
            const auto second = rebuild(again, tools, work.path());
            const auto secondRom = Rom::fromBytes(second.image);
            const auto reopened = CombatArtwork::load(secondRom);
            QCOMPARE(reopened.original(id).source(), art.current(id).source());
            QCOMPARE(reopened.pixels(shared, 0), next.pixels(shared, 0));
            QCOMPARE(u32(second.image, CombatArtwork::descriptorOffset + 12),
                     u32(built.image, CombatArtwork::descriptorOffset + 12));
            auto thirdBytes = second.image + QByteArray(4096, char(0x35));
            const auto thirdRom = Rom::fromBytes(thirdBytes);
            auto third = CombatArtwork::load(thirdRom);
            QString additional;
            for (const auto &row : third.bindings())
                if (row.id != id && row.id != shared && row.policy == 1) {
                    additional = row.id;
                    break;
                }
            QVERIFY(!additional.isEmpty());
            const auto addSprite = third.original(additional);
            int addedChild = -1;
            for (int i = 0; i < addSprite.children().size(); ++i)
                if (addSprite.children()[i].colorOffset >= 0) {
                    addedChild = i;
                    break;
                }
            QVERIFY(addedChild >= 0);
            third.setPixels(additional, addedChild, changed(third, additional, addedChild, 13));
            const auto moved = third.rebuild(thirdRom, third.decodedResources());
            QVERIFY(u32(moved, CombatArtwork::descriptorOffset + 12) >= quint32(thirdBytes.size()));
            QCOMPARE(moved.mid(second.image.size(), 4096), QByteArray(4096, char(0x35)));
            const auto movedArt = CombatArtwork::load(Rom::fromBytes(moved));
            QCOMPARE(movedArt.pixels(id, 0), edit);
            QCOMPARE(movedArt.pixels(shared, 0), next.pixels(shared, 0));
            auto corrupt = moved;
            put32(corrupt, movedArt.binding(id).memberOffset, original.binding(id).resourceKey);
            QVERIFY_THROWS_EXCEPTION(Error, CombatArtwork::load(Rom::fromBytes(corrupt)));
            corrupt = rom.bytes();
            corrupt[CombatArtwork::descriptorOffset] = '!';
            QVERIFY_THROWS_EXCEPTION(Error,
                                     art.rebuild(Rom::fromBytes(corrupt), art.decodedResources()));
        } catch (const Error &e) {
            QFAIL(e.what());
        }
    }
};
QTEST_GUILESS_MAIN(CombatArtworkTests)
#include "combat_artwork_tests.moc"
