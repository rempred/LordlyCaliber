#include "engine/rom.h"
#include "rebuild/elf_linker.h"
#include "rebuild/export_plan.h"
#include "rebuild/shiftable_internal.h"
#include "rebuild/shiftable_linker.h"
#include <QJsonDocument>
#include <QScopeGuard>
#include <QProcess>
#include <QDir>
#include <QSet>
#include <QTemporaryDir>
#include <QtTest>
#include <exception>

using namespace lordly;

namespace {
ShiftableOverride edit(const QString &unit) {
    auto source = readBuildFile(":/game/accepted/library/" + unit);
    return {unit,source,sha256(source),{}};
}

ShiftableOverride force(const QString &scope) { return {{},{},{},scope}; }

ShiftableOverride grow(const QString &unit = "src/overlays/descriptor_00/background_image_decode_tasks.c") {
    auto change = edit(unit);
    change.source += "\nconst unsigned int extra_data[128] = { 7, 8, 9 };\n"
                     "unsigned int extra_helper(unsigned int i) { return extra_data[i & 127]; }\n";
    return change;
}

ShiftableOverride movement() {
    auto change = edit("src/engine/class_table_queries.c");
    change.source.replace("RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, movement_type);",
                          "return (u8)(primary_class_id + secondary_class_id);");
    return change;
}

template<class T> void checked(T test) {
    try { test(); }
    catch (const std::exception &e) { QFAIL(e.what()); }
}
}

class ShiftableLinkerTests final : public QObject {
    Q_OBJECT
    QByteArray retail;
    QString tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
    QTemporaryDir cache;
    QByteArray oldCache = qgetenv("LORDLY_COMPILER_CACHE_DIR");
    QByteArray disabled = qgetenv("LORDLY_DISABLE_COMPILER_CACHE");

    void rejected(const QVector<ShiftableOverride> &changes, const QString &reason,
                  const ShiftableFeatureConstraints &features = {}) {
        auto image = retail;
        try {
            ShiftableLinker(tools).link(retail, image, changes, features);
            QFAIL("Unsafe link accepted");
        } catch (const Error &e) {
            QVERIFY2(QString::fromUtf8(e.what()).contains(reason), e.what());
            QCOMPARE(image, retail);
        }
    }
  private slots:
    void initTestCase() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (tools.isEmpty() || path.isEmpty()) QSKIP("Private US Rev 0 ROM and bundled KMC tools required");
        QVERIFY(cache.isValid());
        qputenv("LORDLY_COMPILER_CACHE_DIR",cache.path().toUtf8());
        qunsetenv("LORDLY_DISABLE_COMPILER_CACHE");
        retail = Rom::open(path).bytes();
        QCOMPARE(sha256(retail), QByteArray("571e83396bc81e70da4c0a20313d82dbd7dfe685f2c37418c8e27f927e2cc67a"));
    }
    void cleanupTestCase() {
        qputenv("LORDLY_COMPILER_CACHE_DIR", oldCache);
        qputenv("LORDLY_DISABLE_COMPILER_CACHE", disabled);
    }
    void zeroEditAndSourceIdentity() {
        checked([&] {
            auto image = retail;
            const auto result = ShiftableLinker(tools).link(retail,image,{});
            QCOMPARE(image, retail);
            QVERIFY(result.writes.isEmpty());
            QCOMPARE(result.layout.scopes.size(),50);
            auto wrong = retail;
            wrong[0x90000] ^= 1;
            QVERIFY_THROWS_EXCEPTION(Error, ShiftableLinker(tools).link(wrong,image,{}));
            rejected({force("slab:early-boot-linear")},"Fixed");
            rejected({force("slab:boot-initialized-data-0003ddc0")},"Fixed");
            auto stale = movement();
            stale.expectedSourceSha256.fill('0');
            rejected({stale},"stale");
        });
    }
    void malformedObjects() {
        checked([&] {
            Compiler(tools).authenticate();
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            atomicWrite(dir.filePath("source.s"),".text\n.globl entry\nentry:\n.word imported\n.section .rodata\n.word 42\n");
            QProcess assembler;
            assembler.setWorkingDirectory(dir.path());
            assembler.start(QDir(tools).filePath("mips-kmc-elf-as.exe"),
                            {"-G","0","-mips3","-mabi=32","-force-n64align","-EB","-o","source.o","source.s"});
            QVERIFY(assembler.waitForFinished());
            QCOMPARE(assembler.exitCode(),0);
            const auto original = readBuildFile(dir.filePath("source.o"));
            const shift::Elf object(original,false,true);
            QCOMPARE(object.relocations.size(),1);
            const auto ro = object.sections.value(".rodata"), rel = object.sections.value(".rel.text");
            auto writable = original;
            put32(writable,ro.header+8,1);
            const shift::Elf normalized(writable,false,true);
            QCOMPARE(u32(writable,ro.header+8),1U);
            QCOMPARE(u32(normalized.bytes,ro.header+8),2U);
            auto reject = [&](quint32 pos, quint32 word) {
                auto bytes = original;
                put32(bytes,pos,word);
                QVERIFY_THROWS_EXCEPTION(Error,shift::Elf(bytes,false,true));
            };
            reject(32,0xfffffff0U);
            reject(36,u32(original,36) | 2);
            reject(ro.header,u32(original,object.sections.value(".text").header));
            reject(ro.header+8,3);
            reject(ro.header+16,0xffffffffU);
            reject(ro.header+32,7);
            reject(rel.offset+4,(u32(original,rel.offset+4) & 0xffffff00U) | 9);
        });
    }
    void forcedFullLink() {
        checked([&] {
            auto image = retail;
            const auto r = ShiftableLinker(tools).link(retail,image,{force("ovl_00")});
            QCOMPARE(r.layout.scopes.value("ovl_00").mode,"full-relink");
            QVERIFY(!r.layout.symbols.isEmpty());
            QVERIFY(!r.layout.relocationWords.isEmpty());
            QVERIFY(r.cacheHits + r.cacheMisses >= 3);
        });
    }
    void knightHp() {
        checked([&] {
            auto change = edit("src/engine/class_table_queries.c");
            change.source.replace("/* 5: Knight */ {\n        (const u8 *)g_resident_names.class_knight, 1, 0, 1, 0,\n        95, 4, 0, 70,",
                                  "/* 5: Knight */ {\n        (const u8 *)g_resident_names.class_knight, 1, 0, 1, 0,\n        125, 4, 0, 70,");
            auto image = retail;
            const auto r = ShiftableLinker(tools).link(retail,image,{change});
            QCOMPARE(r.layout.scopes.value("slab:cold-boot-loader-00040e80").mode,"in-place");
            QCOMPARE(image.size(),retail.size());
            int diffs = 0;
            for (int i = 0; i < retail.size(); ++i) {
                if ((i >= 16 && i < 24) || image.at(i) == retail.at(i)) continue;
                ++diffs;
                QCOMPARE(u8(retail,i),95);
                QCOMPARE(u8(image,i),125);
            }
            QCOMPARE(diffs,1);
            QVERIFY(r.movedSymbolCounts.value("slab:cold-boot-loader-00040e80") == 0);
            const auto crc = image.mid(16,8);
            Rom::updateChecksum(image);
            QCOMPARE(image.mid(16,8),crc);
        });
    }
    void movementQueryDifferential() {
        checked([&] {
            auto image = retail;
            const auto r = ShiftableLinker(tools).link(retail,image,{movement()});
            QVERIFY(r.layout.producerSha256.contains("src/engine/panel_text_input_and_motion.c"));
            bool found = false;
            for (const auto &s : r.layout.symbols) if (s.name == "class_get_front_row_attack_id") {
                QCOMPARE(s.retailVram,0x8016dc2cU);
                QCOMPARE(s.vram,0x8016dbe4U);
                found = true;
            }
            QVERIFY(found);
            QCOMPARE(u32(image,0x55f14),0x0c05b6f9U);
            QCOMPARE(u32(image,0xdbdd8),0x8016dbe4U);
            QCOMPARE(u32(image,0x1641ec),0x8016dbe4U);
            QCOMPARE(u32(image,0x231964),0x0c05b6f9U);
            QCOMPARE(u32(image,0xcf704),0x3c01801fU);
            QCOMPARE(u32(image,0xcf708),0xd4200530U);
            QCOMPARE(u32(image,0xdc410),0x41f00000U);
            int words = 0;
            QSet<QString> touched;
            for (quint32 i = 0; i < retail.size(); i += 4) {
                if ((i >= 16 && i < 24) || (i >= 0x43100 && i < 0x44090) || u32(image,i) == u32(retail,i)) continue;
                ++words;
                QCOMPARE(r.layout.relocationWords.value(i),u32(image,i));
                for (const auto &s : r.layout.scopes) if (s.romStart <= i && i < s.romEnd) touched.insert(s.id);
            }
            QCOMPARE(words,50);
            QCOMPARE(touched.size(),13);
            QCOMPARE(r.cascadedScopes.size(),12);
        });
    }
    void growAndReadBack() {
        checked([&] {
            const QByteArray prior("existing payload");
            ExportPlan plan(retail + prior + '!');
            ShiftableLinkResult r;
            plan.add("shift",{},[&](QByteArray &live) {
                r = ShiftableLinker(tools).link(retail,live,{grow()});
            });
            auto image = plan.run();
            QCOMPARE(image.mid(retail.size(),prior.size()+1),prior+'!');
            const auto s = r.layout.scopes.value("ovl_00");
            QCOMPARE(s.romStart,0x02800020U);
            QCOMPARE(r.relocatedToTail.value("ovl_00"),s.romStart);
            QCOMPARE(s.romEnd,image.size());
            QCOMPARE(r.invalidatedRetailSpans.size(),1);
            const auto serialized = QJsonDocument(r.layout.toJson()).toJson(QJsonDocument::Compact);
            const auto layout = LinkedLayout::fromJson(QJsonDocument::fromJson(serialized).object());
            validateShiftedRomImage(image,layout);
            for (int i = 0; i < 40; i += 4) {
                QCOMPARE(u32(image,0x387c0+i),u32(r.updatedDescriptors.value(0),i));
                auto corrupted = image;
                corrupted[0x387c0+i+3] ^= 1;
                auto copy = layout;
                copy.candidateSha256 = sha256(corrupted);
                QVERIFY_THROWS_EXCEPTION(Error,validateShiftedRomImage(corrupted,copy));
            }
            QVERIFY(!layout.relocationWords.isEmpty());
            auto changed = image;
            changed[layout.relocationWords.firstKey()] ^= 1;
            auto newHash = layout;
            newHash.candidateSha256 = sha256(changed);
            QVERIFY_THROWS_EXCEPTION(Error,validateShiftedRomImage(changed,newHash));
            auto alteredWord = layout;
            alteredWord.relocationWords.first() ^= 1;
            QVERIFY_THROWS_EXCEPTION(Error,validateShiftedRomImage(image,alteredWord));
            image[0x300000] ^= 1;
            QVERIFY_THROWS_EXCEPTION(Error,validateShiftedRomImage(image,layout));
        });
    }
    void displaceSuccessor() {
        checked([&] {
            auto image = retail;
            const auto change = grow("src/overlays/descriptor_08/stage_map_marker_class_images.c");
            auto smaller = edit("src/overlays/descriptor_09/stage_map_unit_and_site_selection.c");
            const auto span = shift::catalog().units.value(smaller.unit)["functionBodies"].toObject()
                              ["stage_map_draw_unit_and_site_selection"].toObject();
            const int start = span["start"].toInt(), length = span["endExclusive"].toInt() - start;
            QCOMPARE(sha256(smaller.source.mid(start,length)),span["sha256"].toString().toLower().toLatin1());
            smaller.source.replace(start,length,"{ return; }");
            const auto r = ShiftableLinker(tools).link(retail,image,{change,smaller});
            const auto a = r.layout.scopes.value("ovl_08"), b = r.layout.scopes.value("ovl_09");
            QVERIFY(b.start > 0x801fda70U);
            QCOMPARE(a.reservationEnd,b.start);
            QCOMPARE(image.mid(0x387c0+8*40,40),a.descriptor());
            QCOMPARE(image.mid(0x387c0+9*40,40),b.descriptor());
            QVERIFY(b.bssEnd <= 0x80214f80U);
        });
    }
    void removedCallback() {
        auto change = edit("src/overlays/descriptor_11/effect_target_placement_and_object_factories.c");
        change.source.replace("s32 func_0024BEA0(s32 position)\n{\n    return (position - 47) / 4 * 38 - 171;\n}","");
        rejected({change},"Removed global func_0024BEA0");
    }
    void commonContract() {
        auto flags = edit("src/engine/stage_flags_and_command_blocks.c");
        auto grown = flags;
        grown.source.replace("u8 D_801951A1;","u8 D_801951A1[64];").replace("D_801951A1 |= 1;","D_801951A1[0] |= 1;");
        rejected({grown},"COMMON size or alignment");
        flags.source.replace("u8 D_801951A1;","u8 D_801951A1 __attribute__((aligned(8)));");
        rejected({flags},"COMMON size or alignment");
    }
    void fixedBootCaller() { rejected({force("ovl_03")},"early-boot-linear"); }
    void tutorialSlab() {
        rejected({force("ovl_18")},"slab overlap");
        rejected({grow("src/overlays/descriptor_18/tutorial_script_interpreter.c")},"slab overlap");
    }
    void titleHeap() {
        rejected({grow("src/overlays/descriptor_15/campaign_start_menu_and_scene_resources.c")},"heap ceiling");
    }
    void arenaBounds() {
        LinkedScope next;
        next.start = 0x80197b80;
        next.reservationEnd = 0x801a0000;
        QVERIFY_THROWS_EXCEPTION(Error,shift::checkArena({next},0x80197b70,false));
        QVector<LinkedScope> many;
        for (int i = 0; i < 4; ++i) {
            next.start = 0x80198000 + 0x1000*i;
            next.reservationEnd = next.start + 0x200;
            many << next;
        }
        QVERIFY_THROWS_EXCEPTION(Error,shift::checkArena(many,0x80197b70,false));
        checked([&] { shift::checkArena(many,0x80197b70,true); });
        many[1].start = many[0].start;
        QVERIFY_THROWS_EXCEPTION(Error,shift::checkArena(many,0x80197b70,true));
    }
    void featureConflicts() {
        rejected({movement()},"Stale fixed RAM",{{{0x110000,0x110004}},{{"slab:cold-boot-loader-00040e80",0x8016dc2c}}});
        rejected({grow()},"abandoned retail",{{{0x66e10,0x66e14}},{}} );
        rejected({movement()},"Fixed ROM write",{{{0x55f14,0x55f18}},{}} );
    }
    void tailLimit() {
        QCOMPARE(shift::tailOffset(0x3ffffef,16),0x3fffff0U);
        QVERIFY_THROWS_EXCEPTION(Error,shift::tailOffset(0x3ffffef,17));
        checked([&] {
            auto image = retail;
            image.resize(0x4000000, char(-1));
            ShiftableLinker(tools).link(retail,image,{});
            image.append('!');
            QVERIFY_THROWS_EXCEPTION(Error,ShiftableLinker(tools).link(retail,image,{}));
        });
    }
    void mutuallyExclusiveOverlays() {
        checked([&] {
            auto image = retail;
            const auto ovl00 = grow("src/overlays/descriptor_00/battle_background_selection_and_loading.c");
            auto ovl17 = grow("src/overlays/descriptor_17/campaign_menu_frame_update.c");
            ovl17.source.replace("extra_", "ovl17_");
            const auto built = ShiftableLinker(tools).link(retail, image, {ovl00, ovl17});
            QVERIFY(built.relocatedToTail.contains("ovl_00"));
            QVERIFY(built.relocatedToTail.contains("ovl_17"));
            QVERIFY(built.updatedDescriptors.contains(0));
            QVERIFY(built.updatedDescriptors.contains(17));
            validateShiftedRomImage(image, built.layout);
        });
    }
    void cacheDeterminism() {
        checked([&] {
            QTemporaryDir isolated;
            QVERIFY(isolated.isValid());
            const auto restore = qScopeGuard([&] {
                qputenv("LORDLY_COMPILER_CACHE_DIR",cache.path().toUtf8());
                qunsetenv("LORDLY_DISABLE_COMPILER_CACHE");
            });
            qputenv("LORDLY_COMPILER_CACHE_DIR",isolated.path().toUtf8());
            auto a = retail, b = retail, c = retail;
            const auto change = grow();
            ShiftableLinker linker(tools);
            const auto cold = linker.link(retail,a,{change});
            const auto warm = linker.link(retail,b,{change});
            qputenv("LORDLY_DISABLE_COMPILER_CACHE","1");
            const auto off = linker.link(retail,c,{change});
            QCOMPARE(cold.cacheHits,0);
            QVERIFY(cold.cacheMisses >= 3);
            QCOMPARE(warm.cacheHits,cold.cacheMisses);
            QCOMPARE(warm.cacheMisses,0);
            QCOMPARE(off.cacheHits,0);
            QCOMPARE(a,b);
            QCOMPARE(a,c);
            QCOMPARE(cold.layout.toJson(),warm.layout.toJson());
            QCOMPARE(warm.layout.toJson(),off.layout.toJson());
        });
    }
};
QTEST_GUILESS_MAIN(ShiftableLinkerTests)
#include "shiftable_linker_tests.moc"
