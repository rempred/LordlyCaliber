#include "engine/graduation_oath.h"
#include "engine/scenario_resources.h"
#include "engine/shiftable_manifest.h"
#include "engine/squad_members.h"
#include "rebuild/accepted_rom.h"
#include <QJsonArray>
#include <QSet>
#include <algorithm>

namespace lordly {
namespace {
void validateOptionText(const QString &text) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || text.size() > 35)
        throw Error("Graduation oath option labels must be 1 to 35 printable ASCII characters");
    for (QChar ch : text)
        if (ch.unicode() < 32 || ch.unicode() > 126)
            throw Error("Graduation oath option labels must use printable ASCII characters");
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
    if (!s.customTemplateId.isEmpty())
        o["customTemplateId"] = s.customTemplateId;
    else {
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
} // namespace

QString GraduationOath::questionPrompt(int questionIndex) {
    static const QStringList prompts = {
        "Question 1 · \"I hold ___ within my sword.\"",
        "Question 2 · \"With my sword, I will sever ___.\"",
        "Question 3 · \"I will beseech the gods for ___.\"",
        "Question 4 · \"I will offer the gods ___.\"",
        "Question 5 · \"I wish for ___ on this land.\"",
        "Question 6 · \"I will rid this land of ___.\"",
    };
    return (questionIndex >= 0 && questionIndex < prompts.size())
               ? prompts[questionIndex]
               : QString("Question %1").arg(questionIndex + 1);
}

QString GraduationOath::archetypeName(int arch) {
    static const QStringList names = {
        "Archetype 1 · Vanguard (Might / HP)",
        "Archetype 2 · Arcane (Magic / INT)",
        "Archetype 3 · Agile (Speed / MEN)",
        "Archetype 4 · Guardian (Defense / VIT)",
    };
    return (arch >= 0 && arch < names.size()) ? names[arch] : QString("Archetype %1").arg(arch + 1);
}

QString GraduationOath::statName(int stat) {
    static const QStringList names = {"HP", "STR", "VIT", "INT", "MEN", "AGI", "DEX", "LUCK"};
    return (stat >= 0 && stat < names.size()) ? names[stat] : QString("Stat %1").arg(stat);
}

QString GraduationOath::oathSlotName(int slot) {
    static const QStringList names = {
        "Graduation Squad 1 (1st Rank)",
        "Graduation Squad 2 (2nd Rank)",
        "Tenne Plains Squad 3 (3rd Rank)",
        "Tenne Plains Squad 4 (4th Rank)",
    };
    return (slot >= 0 && slot < names.size()) ? names[slot] : QString("Squad %1").arg(slot + 1);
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
        useAcceptedOptions ? acceptedRomBytes(optionsRomOffset, optionCount * 41)
                           : bytes.mid(optionsRomOffset, optionCount * 41);
    const QByteArray rankBytes =
        useAcceptedOptions ? acceptedRomBytes(rankGiftsRomOffset, archetypeCount * rankTierCount * giftSlotsPerTier * 2)
                           : bytes.mid(rankGiftsRomOffset, archetypeCount * rankTierCount * giftSlotsPerTier * 2);
    const QByteArray bonusBytes =
        useAcceptedOptions ? acceptedRomBytes(bonusGiftsRomOffset, archetypeCount * bonusSlotsPerArchetype * 2)
                           : bytes.mid(bonusGiftsRomOffset, archetypeCount * bonusSlotsPerArchetype * 2);
    static constexpr qint8 kRetailStatOffsets[archetypeCount * statCount] = {
        5, 3, 1, -3, -1, -3, -1, -5,
        -5, -3, -3, 3, 1, -1, 3, -2,
        -2, -1, -1, 1, 3, 3, 1, -3,
        2, 1, 3, -1, -3, 1, -3, -6,
    };
    const QByteArray statBytes =
        useAcceptedStats ? QByteArray(reinterpret_cast<const char *>(kRetailStatOffsets),
                                      archetypeCount * statCount)
                         : bytes.mid(statOffsetsRomOffset, archetypeCount * statCount);

    for (int i = 0; i < optionCount; ++i) {
        const qsizetype off = qsizetype(i) * 41;
        QByteArray rawText = optBytes.mid(off, 36);
        const int nul = rawText.indexOf('\0');
        if (nul >= 0) rawText.truncate(nul);
        OathOption opt;
        opt.text = QString::fromLatin1(rawText);
        for (int s = 0; s < 5; ++s)
            opt.scores[s] = u8(optBytes, off + 36 + s);
        out.options_[i] = opt;
    }
    for (int r = 0; r < archetypeCount * rankTierCount; ++r)
        for (int c = 0; c < giftSlotsPerTier; ++c)
            out.rankGifts_[r][c] = u16(rankBytes, (r * 4 + c) * 2);
    for (int a = 0; a < archetypeCount; ++a)
        for (int c = 0; c < bonusSlotsPerArchetype; ++c)
            out.bonusGifts_[a][c] = u16(bonusBytes, (a * 2 + c) * 2);
    for (int a = 0; a < archetypeCount; ++a)
        for (int s = 0; s < statCount; ++s)
            out.statOffsets_[a][s] = qint8(u8(statBytes, a * 8 + s));

    out.magnusSlot_.retailTemplateId = retailMagnusTemplate;
    for (int slot = 0; slot < oathSquadSlots; ++slot)
        for (int arch = 0; arch < archetypeCount; ++arch)
            out.oathSlots_[slot][arch].retailTemplateId = retailOathTemplateId(slot, arch);

    try {
        const auto enemies = ScenarioResources::load(rom).enemyData();
        out.retailStartingRecords_[retailMagnusTemplate] =
            loadRecordFromEnemies(enemies, retailMagnusTemplate);
        for (int slot = 0; slot < oathSquadSlots; ++slot)
            for (int arch = 0; arch < archetypeCount; ++arch) {
                const int id = retailOathTemplateId(slot, arch);
                out.retailStartingRecords_[id] = loadRecordFromEnemies(enemies, id);
            }
    } catch (const Error &) {
    }

    out.originalOptions_ = out.options_;
    out.originalRankGifts_ = out.rankGifts_;
    out.originalBonusGifts_ = out.bonusGifts_;
    out.originalStatOffsets_ = out.statOffsets_;
    out.originalMagnusSlot_ = out.magnusSlot_;
    out.originalOathSlots_ = out.oathSlots_;

    if (manifest && !manifest->graduationOath.isEmpty())
        out.apply(manifest->graduationOath);
    return out;
}

void GraduationOath::setOption(int index, const OathOption &option) {
    if (index < 0 || index >= optionCount)
        throw Error("Graduation oath option index out of range");
    validateOptionText(option.text);
    options_[index] = option;
}

void GraduationOath::setRankGift(int arch, int tier, int slot, quint16 itemId) {
    if (arch < 0 || arch >= archetypeCount || tier < 0 || tier >= rankTierCount ||
        slot < 0 || slot >= giftSlotsPerTier)
        throw Error("Graduation gift slot out of range");
    rankGifts_[arch * 3 + tier][slot] = itemId;
}

void GraduationOath::setBonusGift(int arch, int slot, quint16 itemId) {
    if (arch < 0 || arch >= archetypeCount || slot < 0 || slot >= bonusSlotsPerArchetype)
        throw Error("Graduation bonus gift slot out of range");
    bonusGifts_[arch][slot] = itemId;
}

void GraduationOath::setStatOffset(int arch, int stat, qint8 delta) {
    if (arch < 0 || arch >= archetypeCount || stat < 0 || stat >= statCount)
        throw Error("Graduation stat offset index out of range");
    statOffsets_[arch][stat] = delta;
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
    if (slot < 0 || slot >= oathSquadSlots || arch < 0 || arch >= archetypeCount)
        throw Error("Graduation starting squad slot out of range");
    if (!value.customTemplateId.isEmpty() && !findCustomTemplate(value.customTemplateId))
        throw Error("Selected custom recruitment template does not exist");
    if (!value.editedRecord.isEmpty())
        squadMembers(value.editedRecord);
    oathSlots_[slot][arch] = value;
    const int defId = retailOathTemplateId(slot, arch);
    auto &cur = oathSlots_[slot][arch];
    if (cur.customTemplateId.isEmpty() && cur.retailTemplateId == defId &&
        cur.editedRecord == retailTemplateRecord(defId)) {
        cur.editedRecord.clear();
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
    bool removed = false;
    for (int i = 0; i < customTemplates_.size(); ++i) {
        if (customTemplates_[i].id == id) {
            customTemplates_.removeAt(i);
            removed = true;
            break;
        }
    }
    if (!removed)
        throw Error("Custom recruitment template not found");
    if (magnusSlot_.customTemplateId == id)
        magnusSlot_ = originalMagnusSlot_;
    for (int slot = 0; slot < oathSquadSlots; ++slot)
        for (int arch = 0; arch < archetypeCount; ++arch)
            if (oathSlots_[slot][arch].customTemplateId == id)
                oathSlots_[slot][arch] = originalOathSlots_[slot][arch];
}

ResolvedGraduationTemplates GraduationOath::resolveTemplates(const QByteArray &baseEnemies,
                                                             QByteArray *outEnemies) const {
    ResolvedGraduationTemplates res;
    res.magnusTemplateId = retailMagnusTemplate;
    for (int slot = 0; slot < oathSquadSlots; ++slot)
        for (int arch = 0; arch < archetypeCount; ++arch)
            res.oathTemplateIds[slot][arch] = retailOathTemplateId(slot, arch);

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

    // 2. Resolve Magnus and the 16 oath starting squad slots (deduping identical inline edits).
    QMap<QByteArray, int> inlineDedup;
    auto resolveSlot = [&](const StartingSquadSlot &s, int defaultId) -> int {
        if (!s.customTemplateId.isEmpty()) {
            if (!res.customTemplateIds.contains(s.customTemplateId))
                throw Error("Starting squad references missing custom recruitment template");
            res.remapsStoryInterpreter = true;
            return res.customTemplateIds.value(s.customTemplateId);
        }
        if (!s.editedRecord.isEmpty()) {
            res.remapsStoryInterpreter = true;
            if (inlineDedup.contains(s.editedRecord))
                return inlineDedup.value(s.editedRecord);
            const int id = appendRecord(s.editedRecord);
            inlineDedup.insert(s.editedRecord, id);
            return id;
        }
        if (s.retailTemplateId >= 0 && s.retailTemplateId != defaultId) {
            res.remapsStoryInterpreter = true;
            return s.retailTemplateId;
        }
        return defaultId;
    };

    res.magnusTemplateId = resolveSlot(magnusSlot_, retailMagnusTemplate);
    for (int slot = 0; slot < oathSquadSlots; ++slot)
        for (int arch = 0; arch < archetypeCount; ++arch)
            res.oathTemplateIds[slot][arch] =
                resolveSlot(oathSlots_[slot][arch], retailOathTemplateId(slot, arch));

    if (outEnemies)
        *outEnemies = std::move(working);
    return res;
}

void GraduationOath::validate(const ClassData &classes, int itemCount,
                              const QSet<int> &deletedClasses,
                              const QSet<int> &deletedItems) const {
    if (!available_) return;
    for (int i = 0; i < optionCount; ++i)
        validateOptionText(options_[i].text);
    for (int r = 0; r < archetypeCount * rankTierCount; ++r)
        for (int c = 0; c < giftSlotsPerTier; ++c)
            validateGiftId(rankGifts_[r][c], itemCount, deletedItems);
    for (int a = 0; a < archetypeCount; ++a)
        for (int c = 0; c < bonusSlotsPerArchetype; ++c)
            validateGiftId(bonusGifts_[a][c], itemCount, deletedItems);
    for (const auto &tpl : customTemplates_) {
        if (tpl.name.trimmed().isEmpty())
            throw Error("Custom recruitment template requires a name");
        validateSquadRecord(tpl.record, QString("Recruitment template '%1'").arg(tpl.name),
                            classes, itemCount, deletedClasses, deletedItems);
    }
    if (!magnusSlot_.editedRecord.isEmpty())
        validateSquadRecord(magnusSlot_.editedRecord, "Magnus starting squad",
                            classes, itemCount, deletedClasses, deletedItems);
    for (int slot = 0; slot < oathSquadSlots; ++slot)
        for (int arch = 0; arch < archetypeCount; ++arch)
            if (!oathSlots_[slot][arch].editedRecord.isEmpty())
                validateSquadRecord(oathSlots_[slot][arch].editedRecord,
                                    QString("Graduation %1 (%2)")
                                        .arg(oathSlotName(slot), archetypeName(arch)),
                                    classes, itemCount, deletedClasses, deletedItems);
}

bool GraduationOath::optionsModified() const {
    for (int i = 0; i < optionCount; ++i)
        if (options_[i].text != originalOptions_[i].text ||
            options_[i].scores != originalOptions_[i].scores)
            return true;
    return false;
}
bool GraduationOath::giftsModified() const {
    return rankGifts_ != originalRankGifts_ || bonusGifts_ != originalBonusGifts_;
}
bool GraduationOath::statOffsetsModified() const {
    return statOffsets_ != originalStatOffsets_;
}
bool GraduationOath::squadsModified() const {
    if (!customTemplates_.isEmpty() || magnusSlot_ != originalMagnusSlot_)
        return true;
    for (int s = 0; s < oathSquadSlots; ++s)
        for (int a = 0; a < archetypeCount; ++a)
            if (oathSlots_[s][a] != originalOathSlots_[s][a])
                return true;
    return false;
}

void GraduationOath::restoreRetail() {
    options_ = originalOptions_;
    rankGifts_ = originalRankGifts_;
    bonusGifts_ = originalBonusGifts_;
    statOffsets_ = originalStatOffsets_;
    magnusSlot_ = originalMagnusSlot_;
    oathSlots_ = originalOathSlots_;
    customTemplates_.clear();
}

QJsonObject GraduationOath::json() const {
    QJsonObject out;
    if (!modified())
        return out;
    if (optionsModified()) {
        QJsonArray arr;
        for (int i = 0; i < optionCount; ++i) {
            QJsonArray sc;
            for (int k = 0; k < 5; ++k) sc.append(int(options_[i].scores[k]));
            arr.append(QJsonObject{{"text", options_[i].text}, {"scores", sc}});
        }
        out["options"] = arr;
    }
    if (giftsModified()) {
        QJsonArray ranks;
        for (int r = 0; r < archetypeCount * rankTierCount; ++r) {
            QJsonArray row;
            for (int c = 0; c < giftSlotsPerTier; ++c) row.append(int(rankGifts_[r][c]));
            ranks.append(row);
        }
        QJsonArray bonuses;
        for (int a = 0; a < archetypeCount; ++a) {
            QJsonArray row;
            for (int c = 0; c < bonusSlotsPerArchetype; ++c) row.append(int(bonusGifts_[a][c]));
            bonuses.append(row);
        }
        out["rankGifts"] = ranks;
        out["bonusGifts"] = bonuses;
    }
    if (statOffsetsModified()) {
        QJsonArray rows;
        for (int a = 0; a < archetypeCount; ++a) {
            QJsonArray row;
            for (int s = 0; s < statCount; ++s) row.append(int(statOffsets_[a][s]));
            rows.append(row);
        }
        out["statOffsets"] = rows;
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
    QJsonObject oathObj;
    for (int s = 0; s < oathSquadSlots; ++s)
        for (int a = 0; a < archetypeCount; ++a)
            if (oathSlots_[s][a] != originalOathSlots_[s][a])
                oathObj[QString("%1_%2").arg(s).arg(a)] = slotToJson(oathSlots_[s][a]);
    if (!oathObj.isEmpty())
        out["oathSlots"] = oathObj;
    return out;
}

void GraduationOath::apply(const QJsonObject &obj) {
    GraduationOath next = *this;
    next.restoreRetail();
    if (obj.contains("options")) {
        const auto arr = obj["options"].toArray();
        if (arr.size() != optionCount)
            throw Error("graduationOath.options must have 36 entries");
        for (int i = 0; i < optionCount; ++i) {
            const auto o = arr[i].toObject();
            OathOption opt;
            opt.text = o["text"].toString();
            validateOptionText(opt.text);
            const auto sc = o["scores"].toArray();
            if (sc.size() != 5)
                throw Error("Each graduation oath option must have 5 score weights");
            for (int k = 0; k < 5; ++k) {
                const int v = sc[k].toInt(-1);
                if (v < 0 || v > 255)
                    throw Error("Graduation oath score weights must be 0..255");
                opt.scores[k] = quint8(v);
            }
            next.options_[i] = opt;
        }
    }
    if (obj.contains("rankGifts")) {
        const auto ranks = obj["rankGifts"].toArray();
        if (ranks.size() != archetypeCount * rankTierCount)
            throw Error("graduationOath.rankGifts must have 12 rows");
        for (int r = 0; r < archetypeCount * rankTierCount; ++r) {
            const auto row = ranks[r].toArray();
            if (row.size() != giftSlotsPerTier)
                throw Error("Each rankGifts row must have 4 slots");
            for (int c = 0; c < giftSlotsPerTier; ++c) {
                const int v = row[c].toInt(-1);
                if (v != emptyGift && (v < 1 || v > 510))
                    throw Error("Graduation gift equipment ID out of range");
                next.rankGifts_[r][c] = quint16(v);
            }
        }
    }
    if (obj.contains("bonusGifts")) {
        const auto bonuses = obj["bonusGifts"].toArray();
        if (bonuses.size() != archetypeCount)
            throw Error("graduationOath.bonusGifts must have 4 rows");
        for (int a = 0; a < archetypeCount; ++a) {
            const auto row = bonuses[a].toArray();
            if (row.size() != bonusSlotsPerArchetype)
                throw Error("Each bonusGifts row must have 2 slots");
            for (int c = 0; c < bonusSlotsPerArchetype; ++c) {
                const int v = row[c].toInt(-1);
                if (v != emptyGift && (v < 1 || v > 510))
                    throw Error("Graduation bonus gift equipment ID out of range");
                next.bonusGifts_[a][c] = quint16(v);
            }
        }
    }
    if (obj.contains("statOffsets")) {
        const auto rows = obj["statOffsets"].toArray();
        if (rows.size() != archetypeCount)
            throw Error("graduationOath.statOffsets must have 4 rows");
        for (int a = 0; a < archetypeCount; ++a) {
            const auto row = rows[a].toArray();
            if (row.size() != statCount)
                throw Error("Each statOffsets row must have 8 signed values");
            for (int s = 0; s < statCount; ++s) {
                const int v = row[s].toInt(999);
                if (v < -128 || v > 127)
                    throw Error("Graduation stat offsets must be -128..127");
                next.statOffsets_[a][s] = qint8(v);
            }
        }
    }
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
    if (obj.contains("magnusSlot"))
        next.setMagnusSlot(slotFromJson(obj["magnusSlot"].toObject(), retailMagnusTemplate));
    if (obj.contains("oathSlots")) {
        const auto oathObj = obj["oathSlots"].toObject();
        for (int s = 0; s < oathSquadSlots; ++s)
            for (int a = 0; a < archetypeCount; ++a) {
                const QString k = QString("%1_%2").arg(s).arg(a);
                if (oathObj.contains(k))
                    next.setOathSlot(s, a, slotFromJson(oathObj[k].toObject(), retailOathTemplateId(s, a)));
            }
    }
    *this = std::move(next);
}

} // namespace lordly
