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
    void rebindWithPreExistingLiveHook() {
        checked([&] {
            auto image = retail;
            // Non-supersedable 4-byte live hook inside unedited caller func_00102FA0 (0x1038ac).
            const quint32 hookRom = 0x1038acU;
            const quint32 hookWord = 0x0C094000U; // jal 0x80250000
            put32(image, hookRom, hookWord);
            ShiftableFeatureConstraints features;
            features.allowOverflowArena = true;
            features.fixedRomWrites.append({qsizetype(hookRom), qsizetype(hookRom + 4U)});

            // Rebind D_801E8134 (referenced inside func_00102FA0) so func_00102FA0 is rebound
            // while preserving the non-supersedable live hook at 0x1038ac.
            features.rebindExternalSymbols.append({"D_801E8134", 0x80250000U, "ovl_07"});
            const auto built = ShiftableLinker(tools).link(retail, image, {}, features);
            QCOMPARE(u32(image, hookRom), hookWord);
            validateShiftedRomImage(image, built.layout);

            // Tampering with the preserved hook byte must fail func_00102FA0's composed digest.
            {
                auto tampered = image;
                tampered[qsizetype(hookRom)] ^= 0x01;
                auto tamperedLayout = built.layout;
                tamperedLayout.candidateSha256 = sha256(tampered);
                try {
                    validateShiftedRomImage(tampered, tamperedLayout);
                    QFAIL("Tampered preserved hook was not caught");
                } catch (const Error &e) {
                    const QString msg = QString::fromUtf8(e.what());
                    QVERIFY2(msg.contains("Symbol readback failed for func_00102FA0"), e.what());
                    QVERIFY2(msg.contains("rom="), e.what());
                }
            }
            // Tampering with a rebound word inside func_00102FA0 must also fail readback.
            quint32 reboundSite = 0;
            for (auto it = built.layout.relocationWords.cbegin();
                 it != built.layout.relocationWords.cend(); ++it) {
                if (it.key() >= 0x102fa0U && it.key() < 0x105a60U && it.key() != hookRom) {
                    reboundSite = it.key();
                    break;
                }
            }
            QVERIFY(reboundSite != 0);
            {
                auto tampered = image;
                tampered[qsizetype(reboundSite)] ^= 0x01;
                auto tamperedLayout = built.layout;
                tamperedLayout.candidateSha256 = sha256(tampered);
                try {
                    validateShiftedRomImage(tampered, tamperedLayout);
                    QFAIL("Tampered rebound word was not caught");
                } catch (const Error &e) {
                    const QString msg = QString::fromUtf8(e.what());
                    QVERIFY2(msg.contains("Symbol readback failed for func_00102FA0") ||
                             msg.contains("Relocation word mismatch"), e.what());
                }
            }
        });
    }
    void rebindRedundantMovedWriteSkipped() {
        checked([&] {
            ShiftableFeatureConstraints baseFeatures;
            baseFeatures.allowOverflowArena = true;
            baseFeatures.rebindExternalSymbols.append({"D_801F36D8", 0x80250000U, "ovl_07"});
            auto probe = retail;
            const auto baseline = ShiftableLinker(tools).link(retail, probe, {}, baseFeatures);
            quint32 site = 0, targetWord = 0;
            for (auto it = baseline.layout.relocationWords.cbegin();
                 it != baseline.layout.relocationWords.cend(); ++it) {
                if (it.key() >= 1082624U && it.key() < 1082624U + 1440U &&
                    u32(retail, it.key()) != it.value()) {
                    site = it.key();
                    targetWord = it.value();
                    break;
                }
            }
            QVERIFY(site != 0);

            auto image = retail;
            put32(image, site, targetWord);
            auto features = baseFeatures;
            features.fixedRomWrites.append({qsizetype(site), qsizetype(site + 4U)});
            const auto built = ShiftableLinker(tools).link(retail, image, {}, features);
            QCOMPARE(u32(image, site), targetWord);
            for (const auto &w : built.writes) {
                QVERIFY2(w.offset + quint32(w.bytes.size()) <= site || w.offset >= site + 4U,
                         "Redundant moved write should have been skipped");
            }
            validateShiftedRomImage(image, built.layout);
        });
    }
    void rebindMovedConflictFailsFast() {
        checked([&] {
            ShiftableFeatureConstraints baseFeatures;
            baseFeatures.allowOverflowArena = true;
            baseFeatures.rebindExternalSymbols.append({"D_801F36D8", 0x80250000U, "ovl_07"});
            auto probe = retail;
            const auto baseline = ShiftableLinker(tools).link(retail, probe, {}, baseFeatures);
            quint32 site = 0, targetWord = 0;
            for (auto it = baseline.layout.relocationWords.cbegin();
                 it != baseline.layout.relocationWords.cend(); ++it) {
                if (it.key() >= 1082624U && it.key() < 1082624U + 1440U &&
                    u32(retail, it.key()) != it.value()) {
                    site = it.key();
                    targetWord = it.value();
                    break;
                }
            }
            QVERIFY(site != 0);

            // Live ROM divergence on a moved relocation site fails fast with Live ROM conflict.
            {
                auto image = retail;
                put32(image, site, targetWord ^ 0x00000010U);
                try {
                    ShiftableLinker(tools).link(retail, image, {}, baseFeatures);
                    QFAIL("Expected Live ROM conflict");
                } catch (const Error &e) {
                    const QString msg = QString::fromUtf8(e.what());
                    QVERIFY2(msg.contains("Live ROM conflict"), e.what());
                    QVERIFY2(msg.contains("D_801F36D8"), e.what());
                }
            }
            // Fixed ROM write claim on a moved relocation site fails fast with Fixed ROM write conflict.
            {
                auto image = retail;
                put32(image, site, targetWord ^ 0x00000010U);
                auto features = baseFeatures;
                features.fixedRomWrites.append({qsizetype(site), qsizetype(site + 4U)});
                try {
                    ShiftableLinker(tools).link(retail, image, {}, features);
                    QFAIL("Expected Fixed ROM write conflict");
                } catch (const Error &e) {
                    const QString msg = QString::fromUtf8(e.what());
                    QVERIFY2(msg.contains("Fixed ROM write conflict"), e.what());
                    QVERIFY2(msg.contains("D_801F36D8"), e.what());
                }
            }
        });
    }
    void inPlaceRodataLiveCollisionSpills() {
        checked([&] {
            const QString unit = "src/overlays/descriptor_07/stage_map_selection_and_event_handlers.c";
            auto change = edit(unit);
            QVERIFY(change.source.contains("There is NO-TEXT.\\n"));
            change.source.replace("There is NO-TEXT.\\n", "There is OK-TEXT.\\n");

            // "There is NO-TEXT.\n" -> "There is OK-TEXT.\n" mutates bytes +9 and +10.
            // Place a protected live byte at +9 so in-place .rodata collides and spills to overflow.
            const quint32 rodataRom = 1321888U + 9U; // D_801EE460 + 9 ('N')
            auto image = retail;
            const char liveByte = char(retail.at(qsizetype(rodataRom)) ^ 0x55);
            image[qsizetype(rodataRom)] = liveByte;
            ShiftableFeatureConstraints features;
            features.allowOverflowArena = true;
            features.fixedRomWrites.append({qsizetype(rodataRom), qsizetype(rodataRom + 2U)});

            const auto built = ShiftableLinker(tools).link(retail, image, {change}, features);
            QCOMPARE(image.at(qsizetype(rodataRom)), liveByte);
            QVERIFY(built.layout.overflow.romStart != 0);
            bool foundTextInOverflow = false, foundRodataInOverflow = false;
            for (const auto &sym : built.layout.symbols) {
                if (sym.producer == unit && sym.section == ".text") {
                    if (sym.vram != sym.retailVram || sym.vram >= built.layout.overflow.ramBase)
                        foundTextInOverflow = true;
                }
                if (sym.name == "D_801EE460" && sym.vram >= built.layout.overflow.ramBase)
                    foundRodataInOverflow = true;
            }
            QVERIFY(!foundTextInOverflow);
            QVERIFY(foundRodataInOverflow);
            validateShiftedRomImage(image, built.layout);
        });
    }
    void splitAssemblyHelperAndEdgeCases() {
        checked([&] {
            Compiler(tools).authenticate();
            const QByteArray sample(
                "\t.file\t1 \"edge.c\"\r\n"
                "\t.text\r\n"
                "\t.align\t2\r\n"
                "\t.globl\tfn_a # exported function\r\n"
                "\t.ent\tfn_a, 0\r\n"
                "fn_a:\r\n"
                "\taddiu\t$2,$0,1\r\n"
                "\t.section .rodata\r\n"
                "\t.align\t2\r\n"
                "$L10:\r\n"
                "\t.word\t$L11\r\n"
                "\t.text # return to fn_a after switch jump table\r\n"
                "$L11:\r\n"
                "\tjr\t$31\r\n"
                "\tnop\r\n"
                "\t.end\tfn_a\r\n"
                "$Lfe1:\r\n"
                "\t.size\tfn_a,$Lfe1-fn_a\r\n"
                "\t.align\t2\r\n"
                "\t.ent\tfn_b\r\n"
                "fn_b:\r\n"
                "\t.data\r\n"
                "\t.align\t2\r\n"
                "local_static:\r\n"
                "\t.word\t42\r\n"
                "\t.section .text\r\n"
                "\taddiu\t$2,$0,2\r\n"
                "\tjr\t$31\r\n"
                "\tnop\r\n"
                "\t.end\tfn_b\r\n"
                "$Lfe2:\r\n"
                "\t.size\tfn_b,$Lfe2-fn_b\r\n");
            const QByteArray split = splitAssemblyFunctions(sample);
            QVERIFY(split.contains(".section .text.fn_a,\"ax\",@progbits"));
            QVERIFY(split.contains(".section .text.fn_b,\"ax\",@progbits"));
            // Mid-function .text after .section .rodata must return to .text.fn_a, not bare .text.
            const qsizetype roPos = split.indexOf(".section .rodata");
            const qsizetype l11Pos = split.indexOf("$L11:");
            QVERIFY(roPos > 0 && l11Pos > roPos);
            QVERIFY(split.mid(roPos, l11Pos - roPos).contains(".section .text.fn_a,\"ax\",@progbits"));
            // .Lfe1 / .size must remain inside .text.fn_a before fn_b starts.
            const qsizetype sizeAPos = split.indexOf(".size\tfn_a,$Lfe1-fn_a");
            const qsizetype fnBPos = split.indexOf(".section .text.fn_b,\"ax\",@progbits");
            QVERIFY(sizeAPos > l11Pos && fnBPos > sizeAPos);

            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            atomicWrite(dir.filePath("split.s"), split);
            QProcess assembler;
            assembler.setWorkingDirectory(dir.path());
            assembler.start(QDir(tools).filePath("mips-kmc-elf-as.exe"),
                            {"-G", "0", "-mips3", "-mabi=32", "-force-n64align", "-EB", "-o", "split.o", "split.s"});
            QVERIFY(assembler.waitForFinished());
            QCOMPARE(assembler.exitCode(), 0);
            const shift::Elf elf(readBuildFile(dir.filePath("split.o")), false, true, true);
            QCOMPARE(elf.sections.value(".text").size, 0U);
            QVERIFY(elf.sections.value(".text.fn_a").size >= 12U);
            QVERIFY(elf.sections.value(".text.fn_b").size >= 12U);
            QVERIFY(elf.sections.value(".rodata").size >= 4U);
            QVERIFY(elf.sections.value(".data").size >= 4U);
        });
    }
    void perFunctionSplitKeepsSiblingsInPlace() {
        checked([&] {
            const QString unit = "src/overlays/descriptor_09/stage_map_unit_and_site_selection.c";
            auto change = edit(unit);
            const auto span = shift::catalog().units.value(unit)["functionBodies"].toObject()["func_00157EE8"].toObject();
            const int endBrace = span["endExclusive"].toInt() - 1;
            QVERIFY(endBrace > 0);
            const QByteArray growInject =
                "  {\n"
                "    volatile u32 lc_pad = 0;\n"
                "    lc_pad += 1; lc_pad ^= 3; lc_pad += 5; lc_pad ^= 7; lc_pad += 11; lc_pad ^= 13;\n"
                "    lc_pad += 17; lc_pad ^= 19; lc_pad += 23; lc_pad ^= 29; lc_pad += 31; lc_pad ^= 37;\n"
                "    lc_pad += 41; lc_pad ^= 43; lc_pad += 47; lc_pad ^= 53; lc_pad += 59; lc_pad ^= 61;\n"
                "    if (lc_pad == 0xdeadbeefU) o[0x5D8] = 1;\n"
                "  }\n}";
            QCOMPARE(change.source.at(endBrace), '}');
            change.source.replace(endBrace, 1, growInject);

            // Pin an untouched sibling in ovl_09 so ovl_09 uses selective in-place overflow.
            ShiftableFeatureConstraints features;
            features.allowOverflowArena = true;
            features.fixedRamBindings.append({"ovl_09", 0x80206de4U, 4U}); // func_00157F54

            auto image = retail;
            const auto built = ShiftableLinker(tools).link(retail, image, {change}, features);
            QCOMPARE(built.layout.scopes.value("ovl_09").mode, QString("in-place"));
            QVERIFY(built.layout.overflow.romStart != 0);
            // Whole TU .text is 28,796 bytes; per-function split must only spill the single grown function.
            const quint32 overflowCodeBytes = built.layout.overflow.romEnd - built.layout.overflow.romStart;
            QVERIFY2(overflowCodeBytes < 2048U,
                     qPrintable(QString("Overflow code too large: %1").arg(overflowCodeBytes)));

            bool foundGrownInOverflow = false;
            int overflowTextFns = 0;
            for (const auto &sym : built.layout.symbols) {
                if (sym.producer != unit || sym.section != ".text") continue;
                if (sym.name == "func_00157EE8") {
                    QVERIFY(sym.vram >= built.layout.overflow.ramBase);
                    foundGrownInOverflow = true;
                    ++overflowTextFns;
                } else {
                    QCOMPARE(sym.vram, sym.retailVram);
                }
            }
            QVERIFY(foundGrownInOverflow);
            QCOMPARE(overflowTextFns, 1);
            // Untouched sibling func_00157F54 (ROM 0x157f54..0x158024) must have zero writes.
            QCOMPARE(image.mid(0x157f54, 208), retail.mid(0x157f54, 208));
            validateShiftedRomImage(image, built.layout);
        });
    }
    void sameScopeDeadHoleReclamationAndSafety() {
        checked([&] {
            const QString unit = "src/boot/loader_0003f1b0/tu_0003f758.c";
            const QString scopeId = "slab:boot-resource-loader-0003f1b0";
            auto change = edit(unit);
            // Grow bigFn (func_0003f758, retail 500 B at 0x800ea1c8 / ROM 0x3f758, hole [0x800ea1d0, 0x800ea3bc))
            // and smallFn (func_0003F94C, retail 40 B at 0x800ea3bc / ROM 0x3f94c), plus a new global helper
            // so movedSymbolCounts[scope] > 0 exercises checkFeatures.
            const auto bodies = shift::catalog().units.value(unit)["functionBodies"].toObject();
            const int bigStart = bodies["func_0003f758"].toObject()["start"].toInt();
            const int smallStart = bodies["func_0003F94C"].toObject()["start"].toInt();
            QVERIFY(bigStart > 0 && smallStart > bigStart);
            const QByteArray smallGrow =
                "{\n"
                "    volatile u32 lc_s = (u32)channel->request;\n"
                "    lc_s += 3; lc_s ^= 5; lc_s += 7; lc_s ^= 11; lc_s += 13; lc_s ^= 17;\n"
                "    if (lc_s == 0xdeadbeefU) channel->fade = 0;\n";
            const QByteArray bigGrow =
                "{\n"
                "    volatile u32 lc_b = (u32)channel->saved[1];\n"
                "    lc_b += 1; lc_b ^= 2; lc_b += 3; lc_b ^= 4; lc_b += 5; lc_b ^= 6;\n"
                "    lc_b += 7; lc_b ^= 8; lc_b += 9; lc_b ^= 10; lc_b += 11; lc_b ^= 12;\n"
                "    lc_b += 13; lc_b ^= 14; lc_b += 15; lc_b ^= 16; lc_b += 17; lc_b ^= 18;\n"
                "    if (lc_b == 0xdeadbeefU) return;\n";
            change.source.replace(smallStart, 1, smallGrow);
            change.source.replace(bigStart, 1, bigGrow);
            change.source += "\nu32 lc_test_dead_hole_helper(u32 x) { return (x ^ 0x5AU) + 7U; }\n";

            // 1. Happy path: smallFn packs into bigFn's dead hole [0x800ea1d0, 0x800ea3bc),
            //    and an entry-point fixedRamBindings (bytes=1) at smallFn.retailVram passes checkFeatures.
            {
                auto image = retail;
                ShiftableFeatureConstraints features;
                features.allowOverflowArena = true;
                features.fixedRamBindings.append({scopeId, 0x800ea3bcU, 1U});
                const auto built = ShiftableLinker(tools).link(retail, image, {change}, features);
                QVERIFY(built.movedSymbolCounts.value(scopeId) > 0);
                QVERIFY(built.layout.overflow.romStart != 0);
                quint32 bigVram = 0, smallVram = 0, smallSize = 0;
                QString smallScope;
                for (const auto &sym : built.layout.symbols) {
                    if (sym.name == "func_0003f758") bigVram = sym.vram;
                    if (sym.name == "func_0003F94C") {
                        smallVram = sym.vram;
                        smallSize = sym.size;
                        smallScope = sym.scope;
                    }
                }
                QVERIFY(bigVram >= built.layout.overflow.ramBase);
                QCOMPARE(smallScope, scopeId);
                QVERIFY2(smallVram >= 0x800ea1d0U && smallVram + smallSize <= 0x800ea3bcU,
                         qPrintable(QString("Expected smallFn in bigFn dead hole, got 0x%1 (size %2)")
                                        .arg(smallVram, 8, 16, QChar('0'))
                                        .arg(smallSize)));
                const quint32 expectedTramp = 0x08000000U | ((smallVram >> 2) & 0x03FFFFFFU);
                QCOMPARE(u32(image, 0x3f94cU), expectedTramp);
                QCOMPARE(u32(image, 0x3f950U), 0U);
                validateShiftedRomImage(image, built.layout);
            }

            // 2. Negative safety subcase A: protected user-patch live byte inside bigFn's interior body
            //    (0x3f758 + 16) must prevent bigFn's dead hole from being reclaimed; smallFn falls back to overflow.
            {
                auto image = retail;
                const quint32 liveRom = 0x3f758U + 16U;
                const quint32 liveWord = u32(retail, liveRom) ^ 0x00000011U;
                put32(image, liveRom, liveWord);
                ShiftableFeatureConstraints features;
                features.allowOverflowArena = true;
                features.fixedRomWrites.append({qsizetype(liveRom), qsizetype(liveRom + 4U)});
                features.userPatchRanges.append({qsizetype(liveRom), qsizetype(liveRom + 4U)});
                const auto built = ShiftableLinker(tools).link(retail, image, {change}, features);
                QCOMPARE(u32(image, liveRom), liveWord);
                quint32 smallVram = 0;
                for (const auto &sym : built.layout.symbols)
                    if (sym.name == "func_0003F94C") smallVram = sym.vram;
                QVERIFY(smallVram >= built.layout.overflow.ramBase);
                validateShiftedRomImage(image, built.layout);
            }

            // 3. Negative safety subcase B: fixedRamBindings on bigFn entry (0x800ea1c8, bytes=1)
            //    marks bigFn overlapsPinnedRam=true so bigFn relocates via trampoline but does NOT
            //    donate its dead hole; smallFn falls back to overflow.
            {
                auto image = retail;
                ShiftableFeatureConstraints features;
                features.allowOverflowArena = true;
                features.fixedRamBindings.append({scopeId, 0x800ea1c8U, 1U});
                const auto built = ShiftableLinker(tools).link(retail, image, {change}, features);
                quint32 bigVram = 0, smallVram = 0;
                for (const auto &sym : built.layout.symbols) {
                    if (sym.name == "func_0003f758") bigVram = sym.vram;
                    if (sym.name == "func_0003F94C") smallVram = sym.vram;
                }
                QVERIFY(bigVram >= built.layout.overflow.ramBase);
                QVERIFY(smallVram >= built.layout.overflow.ramBase);
                validateShiftedRomImage(image, built.layout);
            }

            // 4. Negative safety subcase C: interior fixedRamBindings inside relocated smallFn (+8, bytes=4)
            //    must still be rejected by checkFeatures.
            {
                ShiftableFeatureConstraints features;
                features.allowOverflowArena = true;
                features.fixedRamBindings.append({scopeId, 0x800ea3bcU + 8U, 4U});
                rejected({change}, "Stale fixed RAM", features);
            }

            // 5. Spilled .rodata dead-hole reclamation: a new const table added to the same unit
            //    spills .rodata past its retail slot and packs into bigFn's remaining dead hole
            //    instead of consuming permanent overflow RAM.
            {
                auto roChange = change;
                roChange.source +=
                    "\nconst u32 lc_test_rodata_dh[8] = {0x11112222U, 0x33334444U, 0x55556666U, 0x77778888U,\n"
                    "                                    0x9999AAAAU, 0xBBBBCCCCU, 0xDDDDEEEEU, 0x12345678U};\n"
                    "u32 lc_test_rodata_reader(u32 i) { return lc_test_rodata_dh[i & 7U]; }\n";
                auto image = retail;
                ShiftableFeatureConstraints features;
                features.allowOverflowArena = true;
                const auto built = ShiftableLinker(tools).link(retail, image, {roChange}, features);
                quint32 roVram = 0, roSize = 0;
                QString roScope;
                for (const auto &sym : built.layout.symbols) {
                    if (sym.name == "lc_test_rodata_dh") {
                        roVram = sym.vram;
                        roSize = sym.size;
                        roScope = sym.scope;
                    }
                }
                QCOMPARE(roScope, scopeId);
                QCOMPARE(roSize, 32U);
                QVERIFY2(roVram >= 0x800ea1d0U && roVram + roSize <= 0x800ea3bcU,
                         qPrintable(QString("Expected spilled .rodata in bigFn dead hole, got 0x%1")
                                        .arg(roVram, 8, 16, QChar('0'))));
                validateShiftedRomImage(image, built.layout);
            }
        });
    }
    void preserveLiveWaveCSiblingInSplitUnit() {
        checked([&] {
            const QString unit = "src/boot/loader_0003f1b0/tu_0003f1b0.c";
            auto change = edit(unit);
            const auto bodies = shift::catalog().units.value(unit)["functionBodies"].toObject();
            const int fnAStart = bodies["func_0003f3c4"].toObject()["start"].toInt();
            const int fnBStart = bodies["func_0003f674"].toObject()["start"].toInt();
            QVERIFY(fnAStart > 0 && fnBStart > fnAStart);

            // Grow both fnB (func_0003f674, has 7-entry .rodata switch jump table at ROM 0x40e10..0x40e2c)
            // and fnA (func_0003f3c4, calls func_0003f674 seven times).
            const QByteArray growB =
                "{\n"
                "    volatile u32 lc_b = (u32)channel->unk00;\n"
                "    lc_b += 1; lc_b ^= 3; lc_b += 5; lc_b ^= 7; lc_b += 11; lc_b ^= 13;\n"
                "    lc_b += 17; lc_b ^= 19; lc_b += 23; lc_b ^= 29; lc_b += 31; lc_b ^= 37;\n"
                "    if (lc_b == 0xdeadbeefU) return;\n";
            const QByteArray growA =
                "{\n"
                "    volatile u32 lc_a = 1;\n"
                "    lc_a += 1; lc_a ^= 3; lc_a += 5; lc_a ^= 7; lc_a += 11; lc_a ^= 13;\n"
                "    lc_a += 17; lc_a ^= 19; lc_a += 23; lc_a ^= 29; lc_a += 31; lc_a ^= 37;\n"
                "    if (lc_a == 0xdeadbeefU) return;\n";
            change.source.replace(fnBStart, 1, growB);
            change.source.replace(fnAStart, 1, growA);

            // Install a protected user-patch j trampoline on fnB (func_0003f674 at ROM 0x3f674 / VRAM 0x800ea0e4).
            const quint32 fnBRom = 0x3f674U;
            const quint32 fnBVram = 0x800ea0e4U;
            const quint32 waveCJump = 0x08094000U; // j 0x80250000
            auto image = retail;
            put32(image, fnBRom, waveCJump);
            put32(image, fnBRom + 4U, 0U);
            ShiftableFeatureConstraints features;
            features.allowOverflowArena = true;
            features.fixedRomWrites.append({qsizetype(fnBRom), qsizetype(fnBRom + 8U)});

            // Zero-Silent-Skip invariant: without an explicit userPatchRanges entry, a Wave A edit
            // colliding with an unexpected protected live ROM write MUST throw rather than silently skip.
            {
                auto failImg = image;
                QVERIFY_THROWS_EXCEPTION(Error, ShiftableLinker(tools).link(retail, failImg, {change}, features));
            }

            // With an explicit userPatchRanges entry, the user patch is preserved and reported.
            features.userPatchRanges.append({qsizetype(fnBRom), qsizetype(fnBRom + 8U)});
            const auto built = ShiftableLinker(tools).link(retail, image, {change}, features);
            QVERIFY(built.skippedWaveCSymbols.contains("func_0003f674"));
            QCOMPARE(u32(image, fnBRom), waveCJump);
            QCOMPARE(u32(image, fnBRom + 4U), 0U);
            // All 7 retail .rodata switch jump-table words targeting func_0003f674 must remain intact.
            QCOMPARE(image.mid(0x40e10, 28), retail.mid(0x40e10, 28));

            // Verify fnA moved to overflow and all 7 jal func_0003f674 instructions target fnBVram (never 0x80000000).
            // Untouched siblings func_0003f1b0 and func_0003f27c stay untouched in-place with zero writes.
            quint32 fnAVram = 0, fnASize = 0;
            for (const auto &sym : built.layout.symbols) {
                if (sym.name == "func_0003f3c4") {
                    fnAVram = sym.vram;
                    fnASize = sym.size;
                }
                if (sym.name == "func_0003f1b0" || sym.name == "func_0003f27c")
                    QCOMPARE(sym.vram, sym.retailVram);
            }
            QVERIFY(fnAVram >= built.layout.overflow.ramBase);
            QVERIFY(fnASize > 688U);
            QCOMPARE(image.mid(0x3f1b0, 0x3f3c4 - 0x3f1b0), retail.mid(0x3f1b0, 0x3f3c4 - 0x3f1b0));

            const quint32 fnAOff = built.layout.overflow.romStart + (fnAVram - built.layout.overflow.ramBase);
            const quint32 expectedJal = 0x0C000000U | ((fnBVram >> 2) & 0x03FFFFFFU);
            int jalHits = 0;
            for (quint32 off = 0; off + 4U <= fnASize; off += 4U) {
                const quint32 w = u32(image, fnAOff + off);
                QVERIFY2(w != 0x0C000000U, "Found zeroed jal 0x80000000 in relocated sibling");
                if (w == expectedJal) ++jalHits;
            }
            QCOMPARE(jalHits, 7);
            validateShiftedRomImage(image, built.layout);

            // Also verify Pass-2-style Wave C body preservation: when a sibling function
            // (func_0003f1b0) has non-supersedable live bytes already in liveImage (no fixedRomWrites
            // entry and no entry j trampoline) plus a supersedableFixedWrites word inside its body,
            // neither monolithic tryLinkScopeInPlace nor linkScopeOverflowSelective may partially
            // splice retail/rebound words into that Wave C-replaced body.
            {
                const quint32 fn1Rom = 0x3f1b0U;
                const quint32 fn1Size = 0xccU;
                QByteArray pass2Img = retail;
                const quint32 waveCWord0 = 0x24020077U; // addiu $v0, $zero, 0x77 (non-j Wave C body)
                const quint32 waveCSupWord = 0x24040001U; // addiu $a0, $zero, 1 at a retail supersedable offset
                put32(pass2Img, fn1Rom, waveCWord0);
                put32(pass2Img, fn1Rom + 12U, waveCSupWord);
                const QByteArray expectedFn1 = pass2Img.mid(qsizetype(fn1Rom), qsizetype(fn1Size));

                auto sameSizeEdit = edit(unit);
                ShiftableFeatureConstraints p2Features;
                p2Features.allowOverflowArena = true;
                p2Features.supersedableFixedWrites.append({qsizetype(fn1Rom + 12U), qsizetype(fn1Rom + 16U)});

                QByteArray imgMono = pass2Img;
                const auto builtMono = ShiftableLinker(tools).link(retail, imgMono, {sameSizeEdit}, p2Features);
                QCOMPARE(imgMono.mid(qsizetype(fn1Rom), qsizetype(fn1Size)), expectedFn1);
                validateShiftedRomImage(imgMono, builtMono.layout);

                QByteArray imgSel = pass2Img;
                auto growEdit = edit(unit);
                growEdit.source.replace(fnAStart, 1, growA);
                const auto builtSel = ShiftableLinker(tools).link(retail, imgSel, {growEdit}, p2Features);
                QCOMPARE(imgSel.mid(qsizetype(fn1Rom), qsizetype(fn1Size)), expectedFn1);
                validateShiftedRomImage(imgSel, builtSel.layout);
            }
        });
    }
    void fullRelinkAlignmentInvariants() {
        checked([&] {
            // 1. Force full-relink on ovl_07 (contains odd-sized unownedBss before D_801F3A38
            //    and stage_map_textures_and_framebuffer.c; apply the standard D_801F0000 hygiene edit).
            {
                auto image = retail;
                auto hygiene = edit("src/lib/stage_map_dispatch_unit_updates.c");
                hygiene.source.replace("extern unsigned char D_801F0000[];", "extern unsigned char D_801F1039[];");
                hygiene.source.replace("D_801F0000[siteStride + 0xE1A]", "D_801F0E18[siteStride + 2]");
                hygiene.source.replace("D_801F0000[guardIdx + 0x1039]", "D_801F1039[guardIdx]");
                const auto built = ShiftableLinker(tools).link(retail, image, {force("ovl_07"), hygiene});
                QCOMPARE(built.layout.scopes.value("ovl_07").mode, QString("full-relink"));
                bool foundF3A38 = false;
                int checkedSyms = 0;
                for (const auto &sym : built.layout.symbols) {
                    if (sym.scope != "ovl_07" || sym.section == ".text" ||
                        sym.binding == "COMMON" || !sym.retailVram)
                        continue;
                    QCOMPARE(sym.vram & 15U, sym.retailVram & 15U);
                    if (sym.name == "D_801F3A38") {
                        QCOMPARE(sym.vram & 3U, 0U);
                        QCOMPARE(sym.vram & 15U, 8U);
                        foundF3A38 = true;
                    }
                    ++checkedSyms;
                }
                QVERIFY(foundF3A38);
                QVERIFY(checkedSyms > 0);
                validateShiftedRomImage(image, built.layout);
            }

            // 2. Force full-relink on ovl_10 (contains battle_scene_state.c .data at 12 mod 16 with
            //    10 8-byte aligned RSP display lists D_801CE930..D_801CEA98, battle_formation_panels.c
            //    hasAuxiliaries .rodata, and battle_scene_scenery_and_terrain.c multi-part .rodata).
            //    Shrink three tiny sound stubs in battle_scene_state.c so ovl_10 fits within its
            //    zero-slack 0x801D0840 ceiling while remaining genuinely edited.
            {
                auto image = retail;
                const QString unit = "src/overlays/descriptor_10/battle_scene_state.c";
                auto stateEdit = edit(unit);
                const auto bodies = shift::catalog().units.value(unit)["functionBodies"].toObject();
                QVector<QPair<int, int>> spans;
                for (const char *fn : {"battle_request_menu_sound_0", "battle_request_menu_sound_1",
                                       "battle_request_menu_sound_2"}) {
                    const auto sp = bodies[fn].toObject();
                    spans.append({sp["start"].toInt(), sp["endExclusive"].toInt()});
                }
                std::sort(spans.begin(), spans.end(),
                          [](const auto &a, const auto &b) { return a.first > b.first; });
                for (const auto &[start, end] : spans) {
                    QVERIFY(start > 0 && end > start);
                    stateEdit.source.replace(start, end - start, "{ return; }");
                }
                const auto built = ShiftableLinker(tools).link(retail, image, {force("ovl_10"), stateEdit});
                QCOMPARE(built.layout.scopes.value("ovl_10").mode, QString("full-relink"));
                bool foundBase = false;
                int foundDls = 0;
                for (const auto &sym : built.layout.symbols) {
                    if (sym.scope != "ovl_10") continue;
                    if (sym.name == "D_801CE8EC") {
                        QCOMPARE(sym.vram & 15U, 12U);
                        foundBase = true;
                    }
                    if (sym.retailVram >= 0x801CE930U && sym.retailVram <= 0x801CEA98U &&
                        sym.producer == unit &&
                        sym.section == ".data" && (sym.retailVram & 7U) == 0U) {
                        QCOMPARE(sym.vram & 7U, 0U);
                        QCOMPARE(sym.vram & 15U, sym.retailVram & 15U);
                        ++foundDls;
                    }
                }
                QVERIFY(foundBase);
                QVERIFY2(foundDls >= 10, qPrintable(QString("Expected >= 10 RSP DLs, got %1").arg(foundDls)));
                validateShiftedRomImage(image, built.layout);
            }
        });
    }
    void spilledSectionPhaseAlignmentAndBssOnlyOverflow() {
        checked([&] {
            // 1. Selective overflow spill of a non-0-mod-16 .data section
            //    (battle_effect_draw_and_updates.c, retail .data at 0x801E659C = phase 12 mod 16)
            //    on both 8 MiB and Stock 4 MiB must preserve exact phase mod 16.
            {
                const QString unit = "src/battle/loader_00213b10/battle_effect_draw_and_updates.c";
                auto dataEdit = edit(unit);
                dataEdit.source +=
                    "\nu32 lc_spill_pad_data[16] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};\n";
                for (const bool target4mb : {false, true}) {
                    auto image = retail;
                    ShiftableFeatureConstraints features;
                    features.allowOverflowArena = true;
                    features.require4mbOverflow = target4mb;
                    const auto built = ShiftableLinker(tools).link(retail, image, {dataEdit}, features);
                    QCOMPARE(built.layout.scopes.value("slab:resource-loader-00213b10").mode, QString("in-place"));
                    QVERIFY(built.layout.overflow.romStart != 0U);
                    if (target4mb) QVERIFY(built.layout.overflow.arenaInitHookRom != 0U);
                    bool foundPhase12 = false;
                    bool foundPhase0 = false;
                    for (const auto &sym : built.layout.symbols) {
                        if (sym.producer != unit || sym.section != ".data" || sym.scope != "overflow:arena")
                            continue;
                        if (sym.name == "D_801E659C") {
                            QCOMPARE(sym.vram & 15U, 12U);
                            foundPhase12 = true;
                        }
                        if (sym.name == "D_801E65A0") {
                            QCOMPARE(sym.vram & 15U, 0U);
                            foundPhase0 = true;
                        }
                    }
                    QVERIFY(foundPhase12);
                    QVERIFY(foundPhase0);
                    validateShiftedRomImage(image, built.layout);
                }
            }

            // 2. BSS-only overflow (no overflow code/rodata/data, only new COMMON BSS) on 8 MiB and 4 MiB.
            {
                auto bssEdit = edit("src/overlays/descriptor_12/effect_task_scheduler.c");
                bssEdit.source += "\nu8 lc_test_bss_only_ring[512];\n";
                ShiftableFeatureConstraints tight;
                tight.allowOverflowArena = tight.require4mbOverflow = true;
                tight.arenaCeiling = 0x803a8000U;
                auto noSpill = retail;
                const auto linked = ShiftableLinker(tools).link(retail, noSpill, {force("ovl_00")}, tight);
                QCOMPARE(linked.layout.overflow.romStart, 0U);
                QCOMPARE(linked.layout.overflow.bssBytes, 0U);
                rejected({bssEdit}, "heap headroom", tight);
                for (const bool target4mb : {false, true}) {
                    auto image = retail;
                    ShiftableFeatureConstraints features;
                    features.allowOverflowArena = true;
                    features.require4mbOverflow = target4mb;
                    const auto built = ShiftableLinker(tools).link(retail, image, {bssEdit}, features);
                    QCOMPARE(built.layout.scopes.value("ovl_12").mode, QString("in-place"));
                    QVERIFY(built.layout.overflow.bssBytes >= 512U);
                    QVERIFY(built.layout.overflow.bootHookRom != 0U);
                    if (target4mb) {
                        QVERIFY(built.layout.overflow.arenaInitHookRom != 0U);
                        QVERIFY(built.layout.overflow.bssBase < 0x80400000U);
                        QVERIFY(built.layout.overflow.bssBase + built.layout.overflow.bssBytes <= 0x80400000U);
                    } else {
                        QCOMPARE(built.layout.overflow.romStart, 0U);
                        QCOMPARE(built.layout.overflow.romEnd, 0U);
                        QVERIFY(built.layout.overflow.bssBase >= 0x80700000U);
                    }
                    bool foundRing = false;
                    for (const auto &sym : built.layout.symbols) {
                        if (sym.name == "lc_test_bss_only_ring") {
                            QCOMPARE(sym.scope, QString("overflow:arena"));
                            QCOMPARE(sym.section, QString(".bss"));
                            QVERIFY(sym.vram >= built.layout.overflow.bssBase);
                            QVERIFY(sym.vram + sym.size <=
                                    built.layout.overflow.bssBase + built.layout.overflow.bssBytes);
                            foundRing = true;
                        }
                    }
                    QVERIFY(foundRing);
                    const auto serialized = QJsonDocument(built.layout.toJson()).toJson(QJsonDocument::Compact);
                    const auto roundTripped =
                        LinkedLayout::fromJson(QJsonDocument::fromJson(serialized).object());
                    QCOMPARE(roundTripped.overflow.bssBase, built.layout.overflow.bssBase);
                    QCOMPARE(roundTripped.overflow.bssBytes, built.layout.overflow.bssBytes);
                    validateShiftedRomImage(image, roundTripped);
                }
            }
        });
    }
};
QTEST_GUILESS_MAIN(ShiftableLinkerTests)
#include "shiftable_linker_tests.moc"
