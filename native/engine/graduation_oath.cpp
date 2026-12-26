#include "engine/graduation_oath.h"
#include "engine/dialogue_archive.h"
#include "engine/dialogues.h"
#include "engine/director.h"
#include "engine/scenario_resources.h"
#include "engine/scene_programs.h"
#include "engine/shiftable_manifest.h"
#include "engine/squad_members.h"
#include "rebuild/accepted_rom.h"
#include <QJsonArray>
#include <QSet>
#include <algorithm>

namespace lordly {
namespace {
// Retail ScoredOption.scores[5] maps logical archetype 0..3 as {0, 1, 3, 2}.
constexpr std::array<int, 4> kArchToRetailScore = {0, 1, 3, 2};

void validateOptionText(const QString &text) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || text.size() > 35)
        throw Error("Graduation oath choice words must be 1 to 35 printable ASCII characters");
    for (QChar ch : text)
        if (ch.unicode() < 32 || ch.unicode() > 126)
            throw Error("Graduation oath choice words must use printable ASCII characters");
}

void validateDialogueText(const QString &text, const QString &field) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || text.size() > 220)
        throw Error(field + " must be 1 to 220 characters");
    for (QChar ch : text) {
        if (ch == '\n' || ch == '\r') continue;
        if (ch.unicode() < 32 || ch.unicode() > 126)
            throw Error(field + " must use printable ASCII characters");
    }
}

void validateGiftId(quint16 id, int itemCount, const QSet<int> &deletedItems) {
    if (id == GraduationOath::emptyGift)
        return;
    if (id < 1 || int(id) >= itemCount || deletedItems.contains(int(id)))
        throw Error(QString("Graduation gift references unavailable equipment ID %1").arg(id));
}

void validateSquadRecord(const QByteArray &rec, const QString &context,
                         const ClassData &classes, int itemCount,
                         const QSet<int> &deletedClasses, const QSet<int> &deletedItems) {
    const auto members = squadMembers(rec);
    validateSquadFormation(members, classes);
    for (const auto &m : members) {
        if (m.classId < 1 || m.classId >= classes.entries().size() ||
            deletedClasses.contains(m.classId))
            throw Error(QString("%1 references unavailable class ID %2").arg(context).arg(m.classId));
        for (int eq : m.equipment) {
            if (eq == 0) continue;
            if (eq < 1 || eq >= itemCount || deletedItems.contains(eq))
                throw Error(QString("%1 references unavailable equipment ID %2").arg(context).arg(eq));
        }
    }
}

QByteArray loadRecordFromEnemies(const QByteArray &enemies, int id) {
    if (id < 0 || qint64(id + 1) * 35 > enemies.size())
        return {};
    return readSquadRecord(enemies, id + 1);
}

QJsonObject slotToJson(const StartingSquadSlot &s) {
    QJsonObject o;
    if (!s.customTemplateId.isEmpty()) {
        o["customTemplateId"] = s.customTemplateId;
    } else {
        o["retailTemplateId"] = s.retailTemplateId;
        if (!s.editedRecord.isEmpty())
            o["editedRecord"] = QString::fromLatin1(s.editedRecord.toHex());
    }
    return o;
}

StartingSquadSlot slotFromJson(const QJsonObject &o, int defaultRetailId) {
    StartingSquadSlot s;
    s.retailTemplateId = defaultRetailId;
    if (o.contains("customTemplateId") && !o["customTemplateId"].toString().isEmpty()) {
        s.customTemplateId = o["customTemplateId"].toString();
    } else {
        if (o.contains("retailTemplateId"))
            s.retailTemplateId = o["retailTemplateId"].toInt(defaultRetailId);
        if (o.contains("editedRecord") && o["editedRecord"].isString())
            s.editedRecord = QByteArray::fromHex(o["editedRecord"].toString().toLatin1());
    }
    return s;
}

QString encodeDialogueLines(const QString &plain) {
    QString s = plain;
    s.replace("\r\n", "\n");
    s.replace('\r', '\n');
    s.replace('\n', "@n");
    return s;
}

QByteArray encodeOdironPromptEntry(const QVector<OathQuestion> &questions) {
    QString src = "Archbishop Odiron@n\"@%0 Gallant,@n I ask thee{T05}\"@p@c";
    for (const auto &q : questions) {
        QString line = encodeDialogueLines(q.promptText.trimmed());
        if (!line.startsWith('"')) line.prepend('"');
        if (!line.endsWith('"')) line.append('"');
        src += line + "@s@c";
    }
    src += "\"Lastly, for whose help@n dost thou call upon?\"@s@c";
    return src.toLatin1();
}

QByteArray encodeMagnusReplyEntry(const QString &replyText) {
    QString line = encodeDialogueLines(replyText.trimmed());
    if (!line.startsWith('"')) line.prepend('"');
    if (!line.endsWith('"')) line.append('"');
    return ("@%0@n" + line + "@a@c").toLatin1();
}
} // namespace

QByteArray GraduationOath::makeStarterRecord(int classId) {
    QByteArray rec(35, 0);
    put8(rec, 0, quint8(classId));
    put8(rec, 6, 5); // Center cell (1-based 5)
    return rec;
}

QString GraduationOath::defaultQuestionPrompt(int questionIndex) {
    static const QStringList prompts = {
        "What dost thou hold within\n thy sword?",
        "What shalt thou sever with\n thy sword?",
        "For what shalt thou beseech\n the gods?",
        "What shalt thou offer\n the gods?",
        "What dost thou wish for?",
        "What shalt thou rid from\n this land?",
    };
    return (questionIndex >= 0 && questionIndex < prompts.size())
               ? prompts[questionIndex]
               : QString("Question %1?").arg(questionIndex + 1);
}

QString GraduationOath::defaultQuestionReply(int questionIndex) {
    static const QStringList replies = {
        "I hold @%7\n within my sword.",
        "With my sword, I will\n sever @%7.",
        "I will beseech the gods\n for @%7.",
        "I will offer the gods\n @%7.",
        "I wish for @%7\n on this land.",
        "I will rid this land\n of @%7.",
    };
    return (questionIndex >= 0 && questionIndex < replies.size())
               ? replies[questionIndex]
               : QString("I choose @%7.");
}

QString GraduationOath::defaultArchetypeName(int arch) {
    static const QStringList names = {
        "Vanguard (Might / HP)",
        "Arcane (Magic / INT)",
        "Agile (Speed / MEN)",
        "Guardian (Defense / VIT)",
    };
    return (arch >= 0 && arch < names.size()) ? names[arch]
                                              : QString("Custom Archetype %1").arg(arch + 1);
}

QString GraduationOath::statName(int stat) {
    static const QStringList names = {"HP", "STR", "VIT", "INT", "MEN", "AGI", "DEX", "LUCK"};
    return (stat >= 0 && stat < names.size()) ? names[stat] : QString("Stat %1").arg(stat);
}

QString GraduationOath::oathSlotName(int slot) {
    static const QStringList names = {
        "Squad 1 · 1st Place (Graduation)",
        "Squad 2 · 2nd Place (Graduation)",
        "Squad 3 · 3rd Place (Tenne Plains)",
        "Squad 4 · 4th Place (Tenne Plains)",
    };
    return (slot >= 0 && slot < names.size()) ? names[slot] : QString("Squad %1").arg(slot + 1);
}

QString GraduationOath::rankOrdinal(int rank) {
    static const QStringList names = {"1st Place", "2nd Place", "3rd Place", "4th Place"};
    return (rank >= 0 && rank < names.size()) ? names[rank] : QString("Rank %1").arg(rank + 1);
}

QString GraduationOath::questionSummary(int q) const {
    if (q < 0 || q >= questions_.size()) return QString("Question %1").arg(q + 1);
    QString line = questions_[q].promptText;
    line.replace('\n', ' ');
    line = line.simplified();
    if (line.size() > 64) line = line.left(61) + "…";
    return QString("Question %1 · \"%2\"").arg(q + 1).arg(line);
}

QString GraduationOath::archetypeDisplayName(int arch) const {
    if (arch < 0 || arch >= archetypes_.size()) return QString("Archetype %1").arg(arch + 1);
    return QString("Archetype %1 · %2").arg(arch + 1).arg(archetypes_[arch].name);
}

GraduationOath GraduationOath::load(const Rom &rom) {
    GraduationOath out;
    if (rom.revision() != 0)
        return out;
    const auto &bytes = rom.bytes();
    if (bytes.size() < qsizetype(bonusGiftsRomOffset + 16))
        return out;
    out.available_ = true;

    const auto manifest = ShiftableManifest::read(rom);
    const bool useAcceptedOptions =
        manifest && (!manifest->graduationOath.isEmpty() ||
                     manifest->shiftedScopes.contains("slab:loader-dma-0029a4c0"));
    const bool useAcceptedStats =
        manifest && (!manifest->graduationOath.isEmpty() ||
                     manifest->shiftedScopes.contains("slab:cold-boot-loader-002447a0"));
    const QByteArray optBytes =
        useAcceptedOptions ? acceptedRomBytes(optionsRomOffset, retailOptionCount * 41)
                           : bytes.mid(optionsRomOffset, retailOptionCount * 41);
    const QByteArray rankBytes =
        useAcceptedOptions
            ? acceptedRomBytes(rankGiftsRomOffset, retailArchetypeCount * retailRankTierCount * retailGiftSlotsPerTier * 2)
            : bytes.mid(rankGiftsRomOffset, retailArchetypeCount * retailRankTierCount * retailGiftSlotsPerTier * 2);
    const QByteArray bonusBytes =
        useAcceptedOptions
            ? acceptedRomBytes(bonusGiftsRomOffset, retailArchetypeCount * retailBonusSlotsPerArchetype * 2)
            : bytes.mid(bonusGiftsRomOffset, retailArchetypeCount * retailBonusSlotsPerArchetype * 2);
    static constexpr qint8 kRetailStatOffsets[retailArchetypeCount * statCount] = {
        5, 3, 1, -3, -1, -3, -1, -5,
        -5, -3, -3, 3, 1, -1, 3, -2,
        -2, -1, -1, 1, 3, 3, 1, -3,
        2, 1, 3, -1, -3, 1, -3, -6,
    };
    const QByteArray statBytes =
        useAcceptedStats ? QByteArray(reinterpret_cast<const char *>(kRetailStatOffsets),
                                      retailArchetypeCount * statCount)
                         : bytes.mid(statOffsetsRomOffset, retailArchetypeCount * statCount);

    // Build 4 retail archetypes
    out.archetypes_.resize(retailArchetypeCount);
    for (int a = 0; a < retailArchetypeCount; ++a) {
        auto &arch = out.archetypes_[a];
        arch.name = defaultArchetypeName(a);
        for (int t = 0; t < retailRankTierCount; ++t) {
            const int rowIdx = a * retailRankTierCount + t;
            for (int c = 0; c < retailGiftSlotsPerTier; ++c) {
                const quint16 itemId = u16(rankBytes, (rowIdx * retailGiftSlotsPerTier + c) * 2);
                if (itemId != emptyGift)
                    arch.rankGifts[t].append(itemId);
            }
        }
        // Tier 3 (4th Place) starts empty in retail
        for (int c = 0; c < retailBonusSlotsPerArchetype; ++c) {
            const quint16 itemId = u16(bonusBytes, (a * retailBonusSlotsPerArchetype + c) * 2);
            if (itemId != emptyGift)
                arch.bonusGifts.append(itemId);
        }
        for (int s = 0; s < statCount; ++s)
            arch.statOffsets[s] = qint8(u8(statBytes, a * statCount + s));
        for (int slot = 0; slot < oathSquadSlots; ++slot)
            arch.oathSlots[slot].retailTemplateId = retailOathTemplateId(slot, a);
    }

    // Build 6 retail questions x 6 choices (converting retail score order {0,1,3,2} -> logical {0,1,2,3})
    out.questions_.resize(retailQuestionCount);
    for (int q = 0; q < retailQuestionCount; ++q) {
        auto &qu = out.questions_[q];
        qu.promptText = defaultQuestionPrompt(q);
        qu.replyText = defaultQuestionReply(q);
        qu.options.resize(retailOptionsPerQuestion);
        for (int c = 0; c < retailOptionsPerQuestion; ++c) {
            const int flat = q * retailOptionsPerQuestion + c;
            const qsizetype off = qsizetype(flat) * 41;
            QByteArray rawText = optBytes.mid(off, 36);
            const int nul = rawText.indexOf('\0');
            if (nul >= 0) rawText.truncate(nul);
            OathOption opt;
            opt.text = QString::fromLatin1(rawText);
            opt.scores.resize(retailArchetypeCount);
            for (int a = 0; a < retailArchetypeCount; ++a)
                opt.scores[a] = u8(optBytes, off + 36 + kArchToRetailScore[a]);
            opt.legacyUnusedScore = u8(optBytes, off + 36 + 4);
            qu.options[c] = std::move(opt);
        }
    }

    out.magnusSlot_.retailTemplateId = retailMagnusTemplate;

    try {
        const auto enemies = ScenarioResources::load(rom).enemyData();
        out.retailStartingRecords_[retailMagnusTemplate] =
            loadRecordFromEnemies(enemies, retailMagnusTemplate);
        for (int slot = 0; slot < oathSquadSlots; ++slot)
            for (int arch = 0; arch < retailArchetypeCount; ++arch) {
                const int id = retailOathTemplateId(slot, arch);
                out.retailStartingRecords_[id] = loadRecordFromEnemies(enemies, id);
            }
    } catch (const Error &) {
    }

    out.originalQuestions_ = out.questions_;
    out.originalArchetypes_ = out.archetypes_;
    out.originalMagnusSlot_ = out.magnusSlot_;

    if (manifest && !manifest->graduationOath.isEmpty())
        out.apply(manifest->graduationOath);
    return out;
}

void GraduationOath::setQuestionPrompt(int q, const QString &prompt) {
    if (q < 0 || q >= questions_.size())
        throw Error("Graduation question index out of range");
    validateDialogueText(prompt, "Question prompt");
    questions_[q].promptText = prompt;
}

void GraduationOath::setQuestionReply(int q, const QString &reply) {
    if (q < 0 || q >= questions_.size())
        throw Error("Graduation question index out of range");
    validateDialogueText(reply, "Magnus oath reply");
    questions_[q].replyText = reply;
}

void GraduationOath::setChoice(int q, int c, const OathOption &option) {
    if (q < 0 || q >= questions_.size() || c < 0 || c >= questions_[q].options.size())
        throw Error("Graduation choice index out of range");
    validateOptionText(option.text);
    if (option.scores.size() != archetypes_.size())
        throw Error("Choice score weight count must match archetype count");
    questions_[q].options[c] = option;
}

int GraduationOath::addQuestion(const QString &prompt, const QString &reply) {
    if (questions_.size() >= maxQuestions)
        throw Error(QString("Maximum of %1 graduation questions reached").arg(maxQuestions));
    const QString p = prompt.trimmed().isEmpty()
                          ? QString("What else dost thou swear?")
                          : prompt;
    const QString r = reply.trimmed().isEmpty()
                          ? QString("I swear by @%7.")
                          : reply;
    validateDialogueText(p, "Question prompt");
    validateDialogueText(r, "Magnus oath reply");
    OathQuestion qu;
    qu.promptText = p;
    qu.replyText = r;
    const QStringList starterWords = {"courage", "wisdom", "swiftness", "resolve"};
    for (int i = 0; i < 4; ++i) {
        OathOption opt;
        opt.text = starterWords[i];
        opt.scores.fill(0, archetypes_.size());
        if (i < archetypes_.size()) opt.scores[i] = 16;
        qu.options.append(std::move(opt));
    }
    questions_.append(std::move(qu));
    return int(questions_.size()) - 1;
}

void GraduationOath::removeQuestion(int q) {
    if (questions_.size() <= minQuestions)
        throw Error("At least 1 graduation question is required");
    if (q < 0 || q >= questions_.size())
        throw Error("Graduation question index out of range");
    questions_.removeAt(q);
}

int GraduationOath::addChoice(int q, const QString &text) {
    if (q < 0 || q >= questions_.size())
        throw Error("Graduation question index out of range");
    auto &opts = questions_[q].options;
    if (opts.size() >= maxChoicesPerQuestion)
        throw Error(QString("Maximum of %1 choices per question reached").arg(maxChoicesPerQuestion));
    const QString word = text.trimmed().isEmpty()
                             ? QString("choice %1").arg(opts.size() + 1)
                             : text;
    validateOptionText(word);
    OathOption opt;
    opt.text = word;
    opt.scores.fill(0, archetypes_.size());
    opts.append(std::move(opt));
    return int(opts.size()) - 1;
}

void GraduationOath::removeChoice(int q, int c) {
    if (q < 0 || q >= questions_.size())
        throw Error("Graduation question index out of range");
    auto &opts = questions_[q].options;
    if (opts.size() <= minChoicesPerQuestion)
        throw Error(QString("Each question requires at least %1 choices").arg(minChoicesPerQuestion));
    if (c < 0 || c >= opts.size())
        throw Error("Graduation choice index out of range");
    opts.removeAt(c);
}

int GraduationOath::addArchetype(const QString &name) {
    if (archetypes_.size() >= maxArchetypes)
        throw Error(QString("Maximum of %1 archetypes reached").arg(maxArchetypes));
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 48)
        throw Error("Archetype name must be 1 to 48 characters");
    OathArchetype arch;
    arch.name = trimmed;
    for (int s = 0; s < oathSquadSlots; ++s) {
        // Default new archetype squads start with a valid editable Soldier/Fighter starter record
        arch.oathSlots[s].retailTemplateId = retailOathTemplateId(s, 0);
        const QByteArray base = retailTemplateRecord(arch.oathSlots[s].retailTemplateId);
        arch.oathSlots[s].editedRecord = base.isEmpty() ? makeStarterRecord(5) : base;
    }
    archetypes_.append(std::move(arch));
    for (auto &qu : questions_)
        for (auto &opt : qu.options)
            opt.scores.append(0);
    return int(archetypes_.size()) - 1;
}

void GraduationOath::renameArchetype(int arch, const QString &name) {
    if (arch < 0 || arch >= archetypes_.size())
        throw Error("Archetype index out of range");
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 48)
        throw Error("Archetype name must be 1 to 48 characters");
    archetypes_[arch].name = trimmed;
}

void GraduationOath::removeArchetype(int arch) {
    if (arch < retailArchetypeCount || arch >= archetypes_.size())
        throw Error("Only custom archetypes (#5 and above) can be deleted");
    archetypes_.removeAt(arch);
    for (auto &qu : questions_)
        for (auto &opt : qu.options)
            if (arch < opt.scores.size())
                opt.scores.removeAt(arch);
    for (auto &extra : extraStartingSquads_) {
        if (extra.conditionArchetype == arch)
            extra.conditionArchetype = -1;
        else if (extra.conditionArchetype > arch)
            extra.conditionArchetype--;
    }
}

void GraduationOath::setRankGifts(int arch, int tier, const QVector<quint16> &items) {
    if (arch < 0 || arch >= archetypes_.size() || tier < 0 || tier >= rankTierCount)
        throw Error("Graduation gift rank tier out of range");
    QVector<quint16> cleaned;
    for (quint16 id : items) {
        if (id == emptyGift || id == 0) continue;
        cleaned.append(id);
    }
    if (cleaned.size() > maxGiftsPerList)
        throw Error(QString("A single gift tier supports at most %1 items").arg(maxGiftsPerList));
    archetypes_[arch].rankGifts[tier] = std::move(cleaned);
}

void GraduationOath::addRankGift(int arch, int tier, quint16 itemId) {
    if (arch < 0 || arch >= archetypes_.size() || tier < 0 || tier >= rankTierCount)
        throw Error("Graduation gift rank tier out of range");
    auto &list = archetypes_[arch].rankGifts[tier];
    if (list.size() >= maxGiftsPerList)
        throw Error(QString("A single gift tier supports at most %1 items").arg(maxGiftsPerList));
    if (itemId == emptyGift || itemId == 0)
        throw Error("Choose a valid equipment item to add");
    list.append(itemId);
}

void GraduationOath::setRankGift(int arch, int tier, int index, quint16 itemId) {
    if (arch < 0 || arch >= archetypes_.size() || tier < 0 || tier >= rankTierCount)
        throw Error("Graduation gift slot out of range");
    auto &list = archetypes_[arch].rankGifts[tier];
    if (itemId == emptyGift || itemId == 0) {
        if (index >= 0 && index < list.size())
            list.removeAt(index);
        return;
    }
    if (index < 0 || index > list.size() || index >= maxGiftsPerList)
        throw Error("Graduation gift slot out of range");
    if (index == list.size())
        list.append(itemId);
    else
        list[index] = itemId;
}

void GraduationOath::removeRankGift(int arch, int tier, int index) {
    if (arch < 0 || arch >= archetypes_.size() || tier < 0 || tier >= rankTierCount)
        throw Error("Graduation gift rank tier out of range");
    auto &list = archetypes_[arch].rankGifts[tier];
    if (index < 0 || index >= list.size())
        throw Error("Graduation gift index out of range");
    list.removeAt(index);
}

void GraduationOath::setBonusGifts(int arch, const QVector<quint16> &items) {
    if (arch < 0 || arch >= archetypes_.size())
        throw Error("Archetype index out of range");
    QVector<quint16> cleaned;
    for (quint16 id : items) {
        if (id == emptyGift || id == 0) continue;
        cleaned.append(id);
    }
    if (cleaned.size() > maxGiftsPerList)
        throw Error(QString("Bonus gifts support at most %1 items").arg(maxGiftsPerList));
    archetypes_[arch].bonusGifts = std::move(cleaned);
}

void GraduationOath::addBonusGift(int arch, quint16 itemId) {
    if (arch < 0 || arch >= archetypes_.size())
        throw Error("Archetype index out of range");
    auto &list = archetypes_[arch].bonusGifts;
    if (list.size() >= maxGiftsPerList)
        throw Error(QString("Bonus gifts support at most %1 items").arg(maxGiftsPerList));
    if (itemId == emptyGift || itemId == 0)
        throw Error("Choose a valid equipment item to add");
    list.append(itemId);
}

void GraduationOath::setBonusGift(int arch, int index, quint16 itemId) {
    if (arch < 0 || arch >= archetypes_.size())
        throw Error("Archetype index out of range");
    auto &list = archetypes_[arch].bonusGifts;
    if (itemId == emptyGift || itemId == 0) {
        if (index >= 0 && index < list.size())
            list.removeAt(index);
        return;
    }
    if (index < 0 || index > list.size() || index >= maxGiftsPerList)
        throw Error("Graduation bonus gift slot out of range");
    if (index == list.size())
        list.append(itemId);
    else
        list[index] = itemId;
}

void GraduationOath::removeBonusGift(int arch, int index) {
    if (arch < 0 || arch >= archetypes_.size())
        throw Error("Archetype index out of range");
    auto &list = archetypes_[arch].bonusGifts;
    if (index < 0 || index >= list.size())
        throw Error("Graduation bonus gift index out of range");
    list.removeAt(index);
}

void GraduationOath::setStatOffset(int arch, int stat, qint8 delta) {
    if (arch < 0 || arch >= archetypes_.size() || stat < 0 || stat >= statCount)
        throw Error("Graduation stat offset index out of range");
    archetypes_[arch].statOffsets[stat] = delta;
}

void GraduationOath::setMagnusSlot(const StartingSquadSlot &slot) {
    if (!slot.customTemplateId.isEmpty() && !findCustomTemplate(slot.customTemplateId))
        throw Error("Selected custom recruitment template does not exist");
    if (!slot.editedRecord.isEmpty())
        squadMembers(slot.editedRecord);
    magnusSlot_ = slot;
    if (magnusSlot_.customTemplateId.isEmpty() &&
        magnusSlot_.retailTemplateId == retailMagnusTemplate &&
        magnusSlot_.editedRecord == retailTemplateRecord(retailMagnusTemplate)) {
        magnusSlot_.editedRecord.clear();
    }
}

void GraduationOath::setOathSlot(int slot, int arch, const StartingSquadSlot &value) {
    if (slot < 0 || slot >= oathSquadSlots || arch < 0 || arch >= archetypes_.size())
        throw Error("Graduation starting squad slot out of range");
    if (!value.customTemplateId.isEmpty() && !findCustomTemplate(value.customTemplateId))
        throw Error("Selected custom recruitment template does not exist");
    if (!value.editedRecord.isEmpty())
        squadMembers(value.editedRecord);
    archetypes_[arch].oathSlots[slot] = value;
    if (arch < retailArchetypeCount) {
        const int defId = retailOathTemplateId(slot, arch);
        auto &cur = archetypes_[arch].oathSlots[slot];
        if (cur.customTemplateId.isEmpty() && cur.retailTemplateId == defId &&
            cur.editedRecord == retailTemplateRecord(defId)) {
            cur.editedRecord.clear();
        }
    }
}

QByteArray GraduationOath::retailTemplateRecord(int templateId) const {
    return retailStartingRecords_.value(templateId);
}

QByteArray GraduationOath::effectiveSlotRecord(const StartingSquadSlot &slot,
                                               const QByteArray &baseEnemies) const {
    if (!slot.customTemplateId.isEmpty()) {
        if (const auto *tpl = findCustomTemplate(slot.customTemplateId))
            return tpl->record;
    }
    if (!slot.editedRecord.isEmpty())
        return slot.editedRecord;
    if (retailStartingRecords_.contains(slot.retailTemplateId))
        return retailStartingRecords_.value(slot.retailTemplateId);
    if (!baseEnemies.isEmpty())
        return loadRecordFromEnemies(baseEnemies, slot.retailTemplateId);
    return {};
}

const ExtraStartingSquad *GraduationOath::findExtraStartingSquad(const QString &id) const {
    for (const auto &s : extraStartingSquads_)
        if (s.id == id)
            return &s;
    return nullptr;
}

QString GraduationOath::addExtraStartingSquad(ExtraStartingSquad squad) {
    const QString trimmed = squad.name.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 64)
        throw Error("Extra starting squad name must be 1 to 64 characters");
    squad.name = trimmed;
    if (squad.conditionArchetype >= archetypes_.size() || squad.conditionArchetype < -1)
        throw Error("Extra starting squad condition archetype out of range");
    if (squad.conditionRank < 0 || squad.conditionRank >= oathSquadSlots)
        throw Error("Extra starting squad condition rank out of range");
    if (!squad.slot.customTemplateId.isEmpty() && !findCustomTemplate(squad.slot.customTemplateId))
        throw Error("Selected custom recruitment template does not exist");
    if (squad.slot.customTemplateId.isEmpty() && squad.slot.editedRecord.isEmpty() &&
        squad.slot.retailTemplateId < 0) {
        squad.slot.editedRecord = makeStarterRecord(5);
    }
    if (!squad.slot.editedRecord.isEmpty())
        squadMembers(squad.slot.editedRecord);

    QSet<QString> used;
    for (const auto &e : extraStartingSquads_) used.insert(e.id);
    if (squad.id.trimmed().isEmpty() || used.contains(squad.id)) {
        int n = extraStartingSquads_.size() + 1;
        do {
            squad.id = QString("extra-squad-%1").arg(n++);
        } while (used.contains(squad.id));
    }
    extraStartingSquads_.append(std::move(squad));
    return extraStartingSquads_.last().id;
}

void GraduationOath::updateExtraStartingSquad(const QString &id, const ExtraStartingSquad &squad) {
    const QString trimmed = squad.name.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 64)
        throw Error("Extra starting squad name must be 1 to 64 characters");
    if (squad.conditionArchetype >= archetypes_.size() || squad.conditionArchetype < -1)
        throw Error("Extra starting squad condition archetype out of range");
    if (squad.conditionRank < 0 || squad.conditionRank >= oathSquadSlots)
        throw Error("Extra starting squad condition rank out of range");
    if (!squad.slot.customTemplateId.isEmpty() && !findCustomTemplate(squad.slot.customTemplateId))
        throw Error("Selected custom recruitment template does not exist");
    if (!squad.slot.editedRecord.isEmpty())
        squadMembers(squad.slot.editedRecord);
    for (auto &e : extraStartingSquads_) {
        if (e.id == id) {
            e = squad;
            e.id = id;
            e.name = trimmed;
            return;
        }
    }
    throw Error("Extra starting squad not found");
}

void GraduationOath::removeExtraStartingSquad(const QString &id) {
    for (int i = 0; i < extraStartingSquads_.size(); ++i) {
        if (extraStartingSquads_[i].id == id) {
            extraStartingSquads_.removeAt(i);
            return;
        }
    }
    throw Error("Extra starting squad not found");
}

const CustomRecruitmentTemplate *GraduationOath::findCustomTemplate(const QString &id) const {
    for (const auto &t : customTemplates_)
        if (t.id == id)
            return &t;
    return nullptr;
}

QString GraduationOath::addCustomTemplate(const QString &name, const QByteArray &record) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 64)
        throw Error("Recruitment template name must be 1 to 64 characters");
    squadMembers(record);
    QSet<QString> used;
    for (const auto &t : customTemplates_) used.insert(t.id);
    int n = customTemplates_.size() + 1;
    QString id;
    do {
        id = QString("recruit-tpl-%1").arg(n++);
    } while (used.contains(id));
    customTemplates_.append({id, trimmed, record});
    return id;
}

void GraduationOath::updateCustomTemplate(const QString &id, const QByteArray &record) {
    squadMembers(record);
    for (auto &t : customTemplates_) {
        if (t.id == id) {
            t.record = record;
            return;
        }
    }
    throw Error("Custom recruitment template not found");
}

void GraduationOath::renameCustomTemplate(const QString &id, const QString &name) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 64)
        throw Error("Recruitment template name must be 1 to 64 characters");
    for (auto &t : customTemplates_) {
        if (t.id == id) {
            t.name = trimmed;
            return;
        }
    }
    throw Error("Custom recruitment template not found");
}

void GraduationOath::removeCustomTemplate(const QString &id) {
    QByteArray snapshot;
    bool removed = false;
    for (int i = 0; i < customTemplates_.size(); ++i) {
        if (customTemplates_[i].id == id) {
            snapshot = customTemplates_[i].record;
            customTemplates_.removeAt(i);
            removed = true;
            break;
        }
    }
    if (!removed)
        throw Error("Custom recruitment template not found");
    if (magnusSlot_.customTemplateId == id)
        magnusSlot_ = originalMagnusSlot_;
    for (int a = 0; a < archetypes_.size(); ++a) {
        for (int s = 0; s < oathSquadSlots; ++s) {
            if (archetypes_[a].oathSlots[s].customTemplateId == id) {
                if (a < originalArchetypes_.size())
                    archetypes_[a].oathSlots[s] = originalArchetypes_[a].oathSlots[s];
                else {
                    archetypes_[a].oathSlots[s].customTemplateId.clear();
                    archetypes_[a].oathSlots[s].editedRecord =
                        snapshot.isEmpty() ? makeStarterRecord(5) : snapshot;
                }
            }
        }
    }
    for (auto &extra : extraStartingSquads_) {
        if (extra.slot.customTemplateId == id) {
            extra.slot.customTemplateId.clear();
            extra.slot.editedRecord = snapshot.isEmpty() ? makeStarterRecord(5) : snapshot;
        }
    }
}

ResolvedGraduationTemplates GraduationOath::resolveTemplates(const QByteArray &baseEnemies,
                                                             QByteArray *outEnemies) const {
    ResolvedGraduationTemplates res;
    res.magnusTemplateId = retailMagnusTemplate;
    res.oathTemplateIds.resize(archetypes_.size());
    for (int a = 0; a < archetypes_.size(); ++a)
        for (int s = 0; s < oathSquadSlots; ++s)
            res.oathTemplateIds[a][s] =
                a < retailArchetypeCount ? retailOathTemplateId(s, a) : retailOathTemplateId(s, 0);

    QByteArray working = baseEnemies;
    QMap<QByteArray, int> existingIndex;
    for (int i = 0; i < working.size() / 35;) {
        const auto head = working.mid(i * 35, 35);
        int advance = 1;
        if (independentSquad(head)) {
            const auto full = readSquadRecord(working, i + 1);
            advance = int(full.size() / 35);
            if (!existingIndex.contains(full))
                existingIndex.insert(full, i);
        } else if (!existingIndex.contains(head)) {
            existingIndex.insert(head, i);
        }
        i += advance;
    }
    auto appendRecord = [&](const QByteArray &rec) -> int {
        if (independentSquad(rec))
            res.usesIndependent = true;
        if (existingIndex.contains(rec))
            return existingIndex.value(rec);
        const int id = int(working.size() / 35);
        if (id + int(rec.size() / 35) > 16383)
            throw Error("Recruitment templates exceed the 14-bit event template ID limit");
        working += rec;
        existingIndex.insert(rec, id);
        return id;
    };

    // 1. Append every custom recruitment template first at deterministic 0-based IDs.
    for (const auto &tpl : customTemplates_) {
        const int id = appendRecord(tpl.record);
        res.customTemplateIds.insert(tpl.id, id);
    }

    // 2. Resolve Magnus, all N * 4 oath starting squad slots, and extra starting squads.
    QMap<QByteArray, int> inlineDedup;
    auto resolveSlot = [&](const StartingSquadSlot &s, int defaultId, bool markRemap) -> int {
        if (!s.customTemplateId.isEmpty()) {
            if (!res.customTemplateIds.contains(s.customTemplateId))
                throw Error("Starting squad references missing custom recruitment template");
            if (markRemap) res.remapsStoryInterpreter = true;
            return res.customTemplateIds.value(s.customTemplateId);
        }
        if (!s.editedRecord.isEmpty()) {
            if (markRemap) res.remapsStoryInterpreter = true;
            if (inlineDedup.contains(s.editedRecord))
                return inlineDedup.value(s.editedRecord);
            const int id = appendRecord(s.editedRecord);
            inlineDedup.insert(s.editedRecord, id);
            return id;
        }
        if (s.retailTemplateId >= 0 && s.retailTemplateId != defaultId) {
            if (markRemap) res.remapsStoryInterpreter = true;
            return s.retailTemplateId;
        }
        return defaultId >= 0 ? defaultId : appendRecord(makeStarterRecord(5));
    };

    res.magnusTemplateId = resolveSlot(magnusSlot_, retailMagnusTemplate, true);
    for (int a = 0; a < archetypes_.size(); ++a) {
        for (int s = 0; s < oathSquadSlots; ++s) {
            const int defId = a < retailArchetypeCount ? retailOathTemplateId(s, a) : -1;
            res.oathTemplateIds[a][s] = resolveSlot(archetypes_[a].oathSlots[s], defId, true);
        }
    }
    if (usesExpandedArchetypes())
        res.remapsStoryInterpreter = true;

    for (const auto &extra : extraStartingSquads_) {
        ResolvedExtraStartingSquad r;
        r.templateId = resolveSlot(extra.slot, extra.slot.retailTemplateId, false);
        r.joinPoint = extra.joinPoint;
        r.conditionArchetype = extra.conditionArchetype;
        r.conditionRank = extra.conditionRank;
        r.applyStatBonus = extra.applyStatBonus;
        res.extraStartingSquads.append(r);
        res.remapsStoryInterpreter = true;
    }

    if (outEnemies)
        *outEnemies = std::move(working);
    return res;
}

void GraduationOath::validate(const ClassData &classes, int itemCount,
                              const QSet<int> &deletedClasses,
                              const QSet<int> &deletedItems) const {
    if (!available_) return;
    if (questions_.size() < minQuestions || questions_.size() > maxQuestions)
        throw Error("Graduation question count out of range");
    if (archetypes_.size() < minArchetypes || archetypes_.size() > maxArchetypes)
        throw Error("Graduation archetype count out of range");
    for (int q = 0; q < questions_.size(); ++q) {
        const auto &qu = questions_[q];
        validateDialogueText(qu.promptText, QString("Question %1 prompt").arg(q + 1));
        validateDialogueText(qu.replyText, QString("Question %1 reply").arg(q + 1));
        if (qu.options.size() < minChoicesPerQuestion || qu.options.size() > maxChoicesPerQuestion)
            throw Error(QString("Question %1 must have %2 to %3 choices")
                            .arg(q + 1)
                            .arg(minChoicesPerQuestion)
                            .arg(maxChoicesPerQuestion));
        for (const auto &opt : qu.options) {
            validateOptionText(opt.text);
            if (opt.scores.size() != archetypes_.size())
                throw Error("Choice score weights do not match archetype count");
        }
    }
    int maxAwardable = 0;
    std::array<int, rankTierCount> maxPerTier{};
    int maxBonus = 0;
    for (int a = 0; a < archetypes_.size(); ++a) {
        const auto &arch = archetypes_[a];
        if (arch.name.trimmed().isEmpty())
            throw Error("Archetype name cannot be empty");
        for (int t = 0; t < rankTierCount; ++t) {
            if (arch.rankGifts[t].size() > maxGiftsPerList)
                throw Error("Gift tier exceeds maximum item limit");
            maxPerTier[t] = std::max(maxPerTier[t], int(arch.rankGifts[t].size()));
            for (quint16 id : arch.rankGifts[t])
                validateGiftId(id, itemCount, deletedItems);
        }
        if (arch.bonusGifts.size() > maxGiftsPerList)
            throw Error("Bonus gifts exceed maximum item limit");
        maxBonus = std::max(maxBonus, int(arch.bonusGifts.size()));
        for (quint16 id : arch.bonusGifts)
            validateGiftId(id, itemCount, deletedItems);
    }
    maxAwardable = maxPerTier[0] + maxPerTier[1] + maxPerTier[2] + maxPerTier[3] + maxBonus;
    if (maxAwardable > maxTotalAwardedGifts)
        throw Error(QString("Combined worst-case gift awards (%1) exceed the %2-item ceremony panel limit")
                        .arg(maxAwardable)
                        .arg(maxTotalAwardedGifts));

    for (const auto &tpl : customTemplates_) {
        if (tpl.name.trimmed().isEmpty())
            throw Error("Custom recruitment template requires a name");
        validateSquadRecord(tpl.record, QString("Recruitment template '%1'").arg(tpl.name),
                            classes, itemCount, deletedClasses, deletedItems);
    }
    if (!magnusSlot_.editedRecord.isEmpty())
        validateSquadRecord(magnusSlot_.editedRecord, "Magnus starting squad",
                            classes, itemCount, deletedClasses, deletedItems);
    for (int a = 0; a < archetypes_.size(); ++a)
        for (int s = 0; s < oathSquadSlots; ++s)
            if (!archetypes_[a].oathSlots[s].editedRecord.isEmpty())
                validateSquadRecord(archetypes_[a].oathSlots[s].editedRecord,
                                    QString("Graduation %1 (%2)")
                                        .arg(oathSlotName(s), archetypeDisplayName(a)),
                                    classes, itemCount, deletedClasses, deletedItems);
    for (const auto &extra : extraStartingSquads_) {
        if (extra.name.trimmed().isEmpty())
            throw Error("Extra starting squad requires a name");
        if (extra.conditionArchetype >= archetypes_.size() || extra.conditionArchetype < -1)
            throw Error(QString("Extra starting squad '%1' references missing archetype").arg(extra.name));
        if (!extra.slot.customTemplateId.isEmpty() && !findCustomTemplate(extra.slot.customTemplateId))
            throw Error(QString("Extra starting squad '%1' references missing custom template").arg(extra.name));
        if (!extra.slot.editedRecord.isEmpty())
            validateSquadRecord(extra.slot.editedRecord,
                                QString("Extra starting squad '%1'").arg(extra.name),
                                classes, itemCount, deletedClasses, deletedItems);
    }
}

bool GraduationOath::usesExpandedQuestions() const {
    if (questions_.size() != retailQuestionCount)
        return true;
    for (const auto &q : questions_)
        if (q.options.size() != retailOptionsPerQuestion)
            return true;
    return false;
}

bool GraduationOath::usesExpandedGifts() const {
    if (usesExpandedArchetypes())
        return true;
    for (const auto &a : archetypes_) {
        if (a.rankGifts[0].size() > retailGiftSlotsPerTier ||
            a.rankGifts[1].size() > retailGiftSlotsPerTier ||
            a.rankGifts[2].size() > retailGiftSlotsPerTier ||
            !a.rankGifts[3].isEmpty() ||
            a.bonusGifts.size() > retailBonusSlotsPerArchetype)
            return true;
    }
    return false;
}

bool GraduationOath::sceneOrDialogueModified() const {
    if (questions_.size() != originalQuestions_.size())
        return true;
    for (int q = 0; q < questions_.size(); ++q) {
        if (questions_[q].promptText != originalQuestions_[q].promptText ||
            questions_[q].replyText != originalQuestions_[q].replyText)
            return true;
    }
    return false;
}

bool GraduationOath::optionsModified() const {
    if (archetypes_.size() != originalArchetypes_.size() ||
        questions_.size() != originalQuestions_.size())
        return true;
    for (int q = 0; q < questions_.size(); ++q)
        if (questions_[q].options != originalQuestions_[q].options)
            return true;
    return false;
}

bool GraduationOath::giftsModified() const {
    if (archetypes_.size() != originalArchetypes_.size())
        return true;
    for (int a = 0; a < archetypes_.size(); ++a) {
        if (archetypes_[a].rankGifts != originalArchetypes_[a].rankGifts ||
            archetypes_[a].bonusGifts != originalArchetypes_[a].bonusGifts)
            return true;
    }
    return false;
}

bool GraduationOath::statOffsetsModified() const {
    if (archetypes_.size() != originalArchetypes_.size())
        return true;
    for (int a = 0; a < archetypes_.size(); ++a)
        if (archetypes_[a].statOffsets != originalArchetypes_[a].statOffsets)
            return true;
    return false;
}

bool GraduationOath::squadsModified() const {
    if (!customTemplates_.isEmpty() || !extraStartingSquads_.isEmpty() ||
        magnusSlot_ != originalMagnusSlot_ || archetypes_.size() != originalArchetypes_.size())
        return true;
    for (int a = 0; a < archetypes_.size(); ++a)
        if (archetypes_[a].oathSlots != originalArchetypes_[a].oathSlots)
            return true;
    return false;
}

bool GraduationOath::archetypesModified() const {
    if (archetypes_.size() != originalArchetypes_.size())
        return true;
    for (int a = 0; a < archetypes_.size(); ++a)
        if (archetypes_[a].name != originalArchetypes_[a].name)
            return true;
    return false;
}

void GraduationOath::restoreRetail() {
    questions_ = originalQuestions_;
    archetypes_ = originalArchetypes_;
    magnusSlot_ = originalMagnusSlot_;
    extraStartingSquads_.clear();
    customTemplates_.clear();
}

void GraduationOath::syncSceneAndDialogue(const GraduationOath &oath, Dialogues &dialogues,
                                          ScenePrograms &scenes) {
    if (!oath.available() || !oath.sceneOrDialogueModified())
        return;

    const int qCount = oath.questionCount();
    // 1. Update Dialogue Archive 1 Entry 1 (Odiron's @s@c prompts) & Magnus's reply entries
    dialogues.setEntry(Dialogues::Table::Primary, ceremonyDialogueArchive, 1,
                       encodeOdironPromptEntry(oath.questions()));

    QVector<int> replyEntryIds(qCount, 2);
    for (int q = 0; q < qCount; ++q) {
        const QByteArray encoded = encodeMagnusReplyEntry(oath.question(q).replyText);
        if (q < retailQuestionCount) {
            const int entryIdx = 2 + q;
            dialogues.setEntry(Dialogues::Table::Primary, ceremonyDialogueArchive, entryIdx, encoded);
            replyEntryIds[q] = entryIdx;
        } else {
            replyEntryIds[q] = dialogues.appendEntry(Dialogues::Table::Primary, ceremonyDialogueArchive, encoded);
        }
    }

    // 2. Rebuild Cutscene 542's question blocks cleanly by cloning the retail Q2 block template
    const auto &selTable = scenes.original().selectors();
    if (ceremonySceneSelector < 0 || ceremonySceneSelector >= selTable.size())
        throw Error("Graduation Ceremony cutscene selector 542 is unavailable");
    const SceneId sceneId(selTable[ceremonySceneSelector]);
    const auto baseProg = scenes.program(sceneId);
    const auto &cmds = baseProg.commands;

    // Locate Q1 transient_render_entity_create [_, 25], Q2 start (dialogue_window_resume [1] after Q1),
    // Q3 start (next dialogue_window_resume [1] after Q2), and Element block start (dialogue_window_resume [1] before preset 32).
    int q1Create = -1, q2Create = -1, elemCreate = -1;
    for (int i = 0; i < cmds.size(); ++i) {
        if (cmds[i].opcode == 0x62 && cmds[i].operands.size() >= 2) {
            const quint32 preset = cmds[i].operands[1];
            if (preset == 25 && q1Create < 0) q1Create = i;
            else if (preset == 26 && q2Create < 0) q2Create = i;
            else if (preset == 32 && elemCreate < 0) elemCreate = i;
        }
    }
    auto prevResumeWin1 = [&](int beforeIdx) -> int {
        for (int i = beforeIdx - 1; i >= 0; --i)
            if (cmds[i].opcode == 0x6 && cmds[i].operands.size() >= 1 && cmds[i].operands[0] == 1)
                return i;
        return -1;
    };
    auto nextResumeWin1 = [&](int afterIdx) -> int {
        for (int i = afterIdx + 1; i < cmds.size(); ++i)
            if (cmds[i].opcode == 0x6 && cmds[i].operands.size() >= 1 && cmds[i].operands[0] == 1)
                return i;
        return -1;
    };

    const int q2Start = q2Create >= 0 ? prevResumeWin1(q2Create) : -1;
    const int q2End = q2Create >= 0 ? nextResumeWin1(q2Create) : -1;
    const int elemStart = elemCreate >= 0 ? prevResumeWin1(elemCreate) : -1;
    if (q1Create < 0 || q2Start < 0 || q2End <= q2Start || elemStart < q2Start)
        throw Error("Graduation Ceremony Cutscene 542 was modified in an unrecognized structure; "
                    "restore Scene 542 or keep 6 questions to avoid conflicting edits");

    DirectorProgram rebuilt;
    rebuilt.commands.reserve(cmds.size() + (qCount - retailQuestionCount) * (q2End - q2Start));
    // Prefix through the end of Question 1 (right before q2Start)
    for (int i = 0; i < q2Start; ++i)
        rebuilt.commands.append(cmds[i]);
    // Ensure Question 1's Magnus reply dialogue window uses replyEntryIds[0] (entry 2)
    for (int i = q1Create; i < q2Start; ++i) {
        if (rebuilt.commands[i].opcode == 0xbf && rebuilt.commands[i].operands.size() >= 3 &&
            rebuilt.commands[i].operands[0] == 2) {
            rebuilt.commands[i].operands[2] = quint32(replyEntryIds[0]);
            break;
        }
    }
    // Emit Questions 2..Q by cloning retail Question 2's command block [q2Start, q2End)
    for (int q = 1; q < qCount; ++q) {
        const quint32 slot = quint32(q % 6);
        const quint32 preset = quint32(q < retailQuestionCount ? (25 + q) : (40 + (q - retailQuestionCount)));
        for (int i = q2Start; i < q2End; ++i) {
            DirectorCommand cmd = cmds[i];
            if (cmd.opcode == 0x62 && cmd.operands.size() >= 2) {
                cmd.operands[0] = slot;
                cmd.operands[1] = preset;
            } else if (cmd.opcode == 0x6a && cmd.operands.size() >= 3) {
                cmd.operands[2] = slot;
            } else if (cmd.opcode == 0xbf && cmd.operands.size() >= 3 && cmd.operands[0] == 2) {
                cmd.operands[2] = quint32(replyEntryIds[q]);
            }
            rebuilt.commands.append(std::move(cmd));
        }
    }
    // Suffix from Element choice's dialogue_window_resume [1] to end of scene
    for (int i = elemStart; i < cmds.size(); ++i)
        rebuilt.commands.append(cmds[i]);

    scenes.replace(sceneId, rebuilt.encode());
}

QJsonObject GraduationOath::json() const {
    QJsonObject out;
    if (!modified())
        return out;
    out["version"] = 2;

    if (archetypesModified() || giftsModified() || statOffsetsModified() || squadsModified()) {
        QJsonArray archArr;
        for (int a = 0; a < archetypes_.size(); ++a) {
            const auto &arch = archetypes_[a];
            QJsonObject ao;
            ao["name"] = arch.name;
            QJsonArray ranks;
            for (int t = 0; t < rankTierCount; ++t) {
                QJsonArray row;
                for (quint16 id : arch.rankGifts[t]) row.append(int(id));
                ranks.append(row);
            }
            ao["rankGifts"] = ranks;
            QJsonArray bonuses;
            for (quint16 id : arch.bonusGifts) bonuses.append(int(id));
            ao["bonusGifts"] = bonuses;
            QJsonArray stats;
            for (int s = 0; s < statCount; ++s) stats.append(int(arch.statOffsets[s]));
            ao["statOffsets"] = stats;
            QJsonArray slotArr;
            for (int s = 0; s < oathSquadSlots; ++s) {
                const int defId = a < retailArchetypeCount ? retailOathTemplateId(s, a) : -1;
                auto slotJson = slotToJson(arch.oathSlots[s]);
                if (a >= retailArchetypeCount && arch.oathSlots[s].editedRecord.isEmpty() &&
                    arch.oathSlots[s].customTemplateId.isEmpty() && defId < 0)
                    slotJson["retailTemplateId"] = arch.oathSlots[s].retailTemplateId;
                slotArr.append(slotJson);
            }
            ao["oathSlots"] = slotArr;
            archArr.append(ao);
        }
        out["archetypes"] = archArr;
    }

    if (optionsModified() || sceneOrDialogueModified()) {
        QJsonArray qArr;
        for (const auto &qu : questions_) {
            QJsonObject qo;
            qo["prompt"] = qu.promptText;
            qo["reply"] = qu.replyText;
            QJsonArray opts;
            for (const auto &opt : qu.options) {
                QJsonArray sc;
                for (quint8 v : opt.scores) sc.append(int(v));
                QJsonObject oo{{"text", opt.text}, {"scores", sc}};
                if (opt.legacyUnusedScore != 0)
                    oo["unusedScore"] = int(opt.legacyUnusedScore);
                opts.append(oo);
            }
            qo["options"] = opts;
            qArr.append(qo);
        }
        out["questions"] = qArr;
    }

    if (!customTemplates_.isEmpty()) {
        QJsonArray tpls;
        for (const auto &t : customTemplates_)
            tpls.append(QJsonObject{{"id", t.id},
                                    {"name", t.name},
                                    {"record", QString::fromLatin1(t.record.toHex())}});
        out["customTemplates"] = tpls;
    }
    if (magnusSlot_ != originalMagnusSlot_)
        out["magnusSlot"] = slotToJson(magnusSlot_);
    if (!extraStartingSquads_.isEmpty()) {
        QJsonArray extras;
        for (const auto &e : extraStartingSquads_) {
            extras.append(QJsonObject{
                {"id", e.id},
                {"name", e.name},
                {"joinPoint", e.joinPoint == StartingJoinPoint::TennePlains ? "tennePlains" : "graduation"},
                {"conditionArchetype", e.conditionArchetype},
                {"conditionRank", e.conditionRank},
                {"applyStatBonus", e.applyStatBonus},
                {"slot", slotToJson(e.slot)},
            });
        }
        out["extraStartingSquads"] = extras;
    }
    return out;
}

void GraduationOath::apply(const QJsonObject &obj) {
    GraduationOath next = *this;
    next.restoreRetail();

    // Custom templates must be loaded first so starting slots can reference them
    if (obj.contains("customTemplates")) {
        QSet<QString> seenIds;
        for (const auto &v : obj["customTemplates"].toArray()) {
            const auto o = v.toObject();
            const QString id = o["id"].toString().trimmed();
            const QString name = o["name"].toString().trimmed();
            const QByteArray rec = QByteArray::fromHex(o["record"].toString().toLatin1());
            if (id.isEmpty() || seenIds.contains(id) || name.isEmpty() || name.size() > 64)
                throw Error("Invalid custom recruitment template entry");
            squadMembers(rec);
            seenIds.insert(id);
            next.customTemplates_.append({id, name, rec});
        }
    }

    const bool isV2 = obj.value("version").toInt(1) >= 2 || obj.contains("archetypes") ||
                      obj.contains("questions") || obj.contains("extraStartingSquads");
    if (isV2) {
        if (obj.contains("archetypes")) {
            const auto archArr = obj["archetypes"].toArray();
            if (archArr.size() < minArchetypes || archArr.size() > maxArchetypes)
                throw Error("graduationOath.archetypes count out of range");
            next.archetypes_.clear();
            next.archetypes_.reserve(archArr.size());
            for (int a = 0; a < archArr.size(); ++a) {
                const auto ao = archArr[a].toObject();
                OathArchetype arch;
                arch.name = ao["name"].toString().trimmed();
                if (arch.name.isEmpty() || arch.name.size() > 48)
                    throw Error("Invalid graduation archetype name");
                const auto ranks = ao["rankGifts"].toArray();
                if (ranks.size() < retailRankTierCount || ranks.size() > rankTierCount)
                    throw Error("Invalid graduation archetype rankGifts");
                for (int t = 0; t < ranks.size(); ++t) {
                    const auto row = ranks[t].toArray();
                    if (row.size() > maxGiftsPerList)
                        throw Error("Graduation gift tier exceeds maximum items");
                    for (const auto &v : row) {
                        const int id = v.toInt(-1);
                        if (id == emptyGift || id == 0) continue;
                        if (id < 1 || id > 510)
                            throw Error("Graduation gift equipment ID out of range");
                        arch.rankGifts[t].append(quint16(id));
                    }
                }
                const auto bonuses = ao["bonusGifts"].toArray();
                if (bonuses.size() > maxGiftsPerList)
                    throw Error("Graduation bonus gifts exceed maximum items");
                for (const auto &v : bonuses) {
                    const int id = v.toInt(-1);
                    if (id == emptyGift || id == 0) continue;
                    if (id < 1 || id > 510)
                        throw Error("Graduation bonus gift equipment ID out of range");
                    arch.bonusGifts.append(quint16(id));
                }
                const auto stats = ao["statOffsets"].toArray();
                if (stats.size() != statCount)
                    throw Error("Each archetype statOffsets must have 8 signed values");
                for (int s = 0; s < statCount; ++s) {
                    const int v = stats[s].toInt(999);
                    if (v < -128 || v > 127)
                        throw Error("Graduation stat offsets must be -128..127");
                    arch.statOffsets[s] = qint8(v);
                }
                const auto slotArr = ao["oathSlots"].toArray();
                if (slotArr.size() != oathSquadSlots)
                    throw Error("Each archetype must define 4 starting squad slots");
                for (int s = 0; s < oathSquadSlots; ++s) {
                    const int defId = a < retailArchetypeCount ? retailOathTemplateId(s, a)
                                                               : retailOathTemplateId(s, 0);
                    arch.oathSlots[s] = slotFromJson(slotArr[s].toObject(), defId);
                    if (!arch.oathSlots[s].customTemplateId.isEmpty() &&
                        !next.findCustomTemplate(arch.oathSlots[s].customTemplateId))
                        throw Error("Oath starting squad references missing custom template");
                    if (!arch.oathSlots[s].editedRecord.isEmpty())
                        squadMembers(arch.oathSlots[s].editedRecord);
                }
                next.archetypes_.append(std::move(arch));
            }
            // Resize default questions' score vectors if only archetypes changed without questions
            for (auto &qu : next.questions_)
                for (auto &opt : qu.options)
                    opt.scores.resize(next.archetypes_.size(), 0);
        }

        if (obj.contains("questions")) {
            const auto qArr = obj["questions"].toArray();
            if (qArr.size() < minQuestions || qArr.size() > maxQuestions)
                throw Error("graduationOath.questions count out of range");
            next.questions_.clear();
            next.questions_.reserve(qArr.size());
            for (int q = 0; q < qArr.size(); ++q) {
                const auto qo = qArr[q].toObject();
                OathQuestion qu;
                qu.promptText = qo["prompt"].toString();
                qu.replyText = qo["reply"].toString();
                validateDialogueText(qu.promptText, "Question prompt");
                validateDialogueText(qu.replyText, "Question reply");
                const auto opts = qo["options"].toArray();
                if (opts.size() < minChoicesPerQuestion || opts.size() > maxChoicesPerQuestion)
                    throw Error("Graduation question choice count out of range");
                for (const auto &ov : opts) {
                    const auto oo = ov.toObject();
                    OathOption opt;
                    opt.text = oo["text"].toString();
                    validateOptionText(opt.text);
                    const auto sc = oo["scores"].toArray();
                    if (sc.size() != next.archetypes_.size())
                        throw Error("Choice score count does not match archetype count");
                    opt.scores.resize(sc.size());
                    for (int a = 0; a < sc.size(); ++a) {
                        const int v = sc[a].toInt(-1);
                        if (v < 0 || v > 255)
                            throw Error("Graduation oath score weights must be 0..255");
                        opt.scores[a] = quint8(v);
                    }
                    opt.legacyUnusedScore = quint8(std::clamp(oo["unusedScore"].toInt(0), 0, 255));
                    qu.options.append(std::move(opt));
                }
                next.questions_.append(std::move(qu));
            }
        }

        if (obj.contains("magnusSlot"))
            next.setMagnusSlot(slotFromJson(obj["magnusSlot"].toObject(), retailMagnusTemplate));

        if (obj.contains("extraStartingSquads")) {
            QSet<QString> seenExtra;
            for (const auto &ev : obj["extraStartingSquads"].toArray()) {
                const auto eo = ev.toObject();
                ExtraStartingSquad e;
                e.id = eo["id"].toString().trimmed();
                e.name = eo["name"].toString().trimmed();
                if (e.id.isEmpty() || seenExtra.contains(e.id))
                    throw Error("Duplicate or empty extra starting squad ID");
                seenExtra.insert(e.id);
                e.joinPoint = eo["joinPoint"].toString() == "tennePlains"
                                  ? StartingJoinPoint::TennePlains
                                  : StartingJoinPoint::Graduation;
                e.conditionArchetype = eo["conditionArchetype"].toInt(-1);
                e.conditionRank = eo["conditionRank"].toInt(0);
                e.applyStatBonus = eo["applyStatBonus"].toBool(true);
                e.slot = slotFromJson(eo["slot"].toObject(), -1);
                next.addExtraStartingSquad(std::move(e));
            }
        }
    } else {
        // Legacy v1 manifest compatibility
        if (obj.contains("options")) {
            const auto arr = obj["options"].toArray();
            if (arr.size() != retailOptionCount)
                throw Error("graduationOath.options must have 36 entries");
            for (int q = 0; q < retailQuestionCount; ++q) {
                for (int c = 0; c < retailOptionsPerQuestion; ++c) {
                    const auto o = arr[q * retailOptionsPerQuestion + c].toObject();
                    OathOption opt;
                    opt.text = o["text"].toString();
                    validateOptionText(opt.text);
                    const auto sc = o["scores"].toArray();
                    if (sc.size() != 5)
                        throw Error("Each graduation oath option must have 5 score weights");
                    opt.scores.resize(retailArchetypeCount);
                    for (int a = 0; a < retailArchetypeCount; ++a) {
                        const int v = sc[kArchToRetailScore[a]].toInt(-1);
                        if (v < 0 || v > 255)
                            throw Error("Graduation oath score weights must be 0..255");
                        opt.scores[a] = quint8(v);
                    }
                    const int unused = sc[4].toInt(-1);
                    if (unused < 0 || unused > 255)
                        throw Error("Graduation oath score weights must be 0..255");
                    opt.legacyUnusedScore = quint8(unused);
                    next.questions_[q].options[c] = std::move(opt);
                }
            }
        }
        if (obj.contains("rankGifts")) {
            const auto ranks = obj["rankGifts"].toArray();
            if (ranks.size() != retailArchetypeCount * retailRankTierCount)
                throw Error("graduationOath.rankGifts must have 12 rows");
            for (int a = 0; a < retailArchetypeCount; ++a) {
                for (int t = 0; t < retailRankTierCount; ++t) {
                    const auto row = ranks[a * retailRankTierCount + t].toArray();
                    if (row.size() != retailGiftSlotsPerTier)
                        throw Error("Each rankGifts row must have 4 slots");
                    next.archetypes_[a].rankGifts[t].clear();
                    for (int c = 0; c < retailGiftSlotsPerTier; ++c) {
                        const int v = row[c].toInt(-1);
                        if (v != emptyGift && (v < 1 || v > 510))
                            throw Error("Graduation gift equipment ID out of range");
                        if (v != emptyGift)
                            next.archetypes_[a].rankGifts[t].append(quint16(v));
                    }
                }
            }
        }
        if (obj.contains("bonusGifts")) {
            const auto bonuses = obj["bonusGifts"].toArray();
            if (bonuses.size() != retailArchetypeCount)
                throw Error("graduationOath.bonusGifts must have 4 rows");
            for (int a = 0; a < retailArchetypeCount; ++a) {
                const auto row = bonuses[a].toArray();
                if (row.size() != retailBonusSlotsPerArchetype)
                    throw Error("Each bonusGifts row must have 2 slots");
                next.archetypes_[a].bonusGifts.clear();
                for (int c = 0; c < retailBonusSlotsPerArchetype; ++c) {
                    const int v = row[c].toInt(-1);
                    if (v != emptyGift && (v < 1 || v > 510))
                        throw Error("Graduation bonus gift equipment ID out of range");
                    if (v != emptyGift)
                        next.archetypes_[a].bonusGifts.append(quint16(v));
                }
            }
        }
        if (obj.contains("statOffsets")) {
            const auto rows = obj["statOffsets"].toArray();
            if (rows.size() != retailArchetypeCount)
                throw Error("graduationOath.statOffsets must have 4 rows");
            for (int a = 0; a < retailArchetypeCount; ++a) {
                const auto row = rows[a].toArray();
                if (row.size() != statCount)
                    throw Error("Each statOffsets row must have 8 signed values");
                for (int s = 0; s < statCount; ++s) {
                    const int v = row[s].toInt(999);
                    if (v < -128 || v > 127)
                        throw Error("Graduation stat offsets must be -128..127");
                    next.archetypes_[a].statOffsets[s] = qint8(v);
                }
            }
        }
        if (obj.contains("magnusSlot"))
            next.setMagnusSlot(slotFromJson(obj["magnusSlot"].toObject(), retailMagnusTemplate));
        if (obj.contains("oathSlots")) {
            const auto oathObj = obj["oathSlots"].toObject();
            for (int s = 0; s < oathSquadSlots; ++s)
                for (int a = 0; a < retailArchetypeCount; ++a) {
                    const QString k = QString("%1_%2").arg(s).arg(a);
                    if (oathObj.contains(k))
                        next.setOathSlot(s, a, slotFromJson(oathObj[k].toObject(), retailOathTemplateId(s, a)));
                }
        }
    }
    *this = std::move(next);
}

} // namespace lordly
