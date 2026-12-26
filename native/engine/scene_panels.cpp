#include "engine/scene_panels.h"
#include "engine/avatar_artwork.h"
#include "engine/consumable_data.h"
#include "engine/image.h"
#include "engine/item_data.h"
#include "engine/scene_report_art.h"
#include "engine/text.h"
#include "game/director/panel_animation.h"
#include <QPainter>
#include <algorithm>
namespace lordly {
namespace {
uint8_t *bytes(QByteArray &b) {
    return reinterpret_cast<uint8_t *>(b.data());
}
void checkSlot(int slot) {
    if (slot < 0 || slot >= 14)
        throw Error("Panel slot is outside 0..13");
}
QString label(const QByteArray &b) {
    QString out;
    for (int i = 0; i < b.size(); ++i) {
        const auto c = u8(b, i);
        if (c == 0x0e || c == 0x0f)
            continue;
        if (c == 0x10 && i + 1 < b.size()) {
            ++i;
            out += ' ';
            continue;
        }
        if (c < 0x80)
            out += QChar(c);
        else if (c == 0x82 && i + 1 < b.size() && u8(b, i + 1) >= 0x4f && u8(b, i + 1) <= 0x58)
            out += QChar('0' + u8(b, ++i) - 0x4f);
        else if (c == 0x81 && i + 1 < b.size()) {
            const auto d = u8(b, ++i);
            out += d == 0x46   ? QChar(':')
                   : d == 0xaa ? QChar(0x2191)
                   : d == 0xab ? QChar(0x2193)
                               : QChar(0xfffd);
        } else
            out += QChar(0xfffd);
    }
    return out;
}
} // namespace
QString ScenePanels::confirmationChoice(const Rom &rom, int index) {
    rom.requireSupported();
    if (rom.revision() || index < 0 || index > 1)
        throw Error("Unsupported confirmation choice");
    // Renderer ROM54AE4/54B38 uses live8018FE10/8018FE14. Resident
    // DMA40E80->8016AF80 qualifies these four-byte strings at ROM65D10/14.
    const int at = 0x65d10 + index * 4;
    const auto bytes = rom.bytes().mid(at, 4);
    const auto end = bytes.indexOf(char(0));
    if (end < 0)
        throw Error("Confirmation choice has no bounded terminator");
    return label(bytes.first(end));
}
QByteArray ScenePanels::currentRewardBytes(quint16 item) const {
    if (items_ && !(item & ~0x1ff)) {
        if (item >= items_->entries().size())
            throw Error("Reward item exceeds project items");
        return items_->entries()[item].name;
    }
    return rewardBytes(rom_, item);
}
QString ScenePanels::rewardName(const Rom &rom, quint16 item) {
    return decodeText(rewardBytes(rom, item)).replace('\n', ' ');
}
QByteArray ScenePanels::rewardBytes(const Rom &rom, quint16 item) {
    rom.requireSupported();
    if (rom.revision())
        throw Error("Reward names currently require US revision zero");
    const bool consumable = (item & 0x200) != 0;
    const int index = item & 0x1ff;
    if (!consumable && !(item & ~0x3ff)) {
        const auto data = ItemData::load(rom);
        if (index >= data.entries().size())
            throw Error("Reward item exceeds the loaded table");
        return data.entries()[index].name;
    }
    if (consumable && !(item & ~0x3ff)) {
        const auto data = ConsumableData::load(rom);
        if (index >= data.entries().size())
            throw Error("Reward consumable exceeds the loaded table");
        return data.entries()[index].name;
    }
    if ((item & ~0x3ff) || index >= 45)
        throw Error("Reward item is outside the current native table");
    const quint32 pointer =
        u32(rom.bytes(), (consumable ? 0x645cc : 0x6230c) + index * (consumable ? 12 : 32));
    // Qualified resident item-name storage, not the early-boot ROM/RAM mapping.
    const quint32 lower = consumable ? 0x80190380U : 0x8018b4b0U;
    const quint32 upper = consumable ? 0x801906c4U : 0x8018c40cU;
    if ((pointer < lower || pointer >= upper) && (consumable || pointer != 0x8019037cU))
        throw Error("Reward name uses an unsupported relocated string pool");
    const qsizetype at = 0x613b0 + (pointer - 0x8018b4b0U);
    const auto end = rom.bytes().indexOf('\0', at);
    if (end < at || end - at > 96)
        throw Error("Reward name has no bounded terminator");
    return rom.bytes().mid(at, end - at);
}
const QByteArray &ScenePanels::ownerData(int slot) const {
    checkSlot(slot);
    if (!owners_[slot])
        throw Error("Panel owner is absent");
    return owners_[slot]->data;
}
QByteArray ScenePanels::resource(quint32 key) const {
    if (!key || (key & 1) || key >= 0x10000000)
        throw Error("Invalid panel resource key");
    const quint32 at = key + 0x594280, size = u32(rom_.bytes(), at);
    if (size > 1024 * 1024 || quint64(at) + 4 + size > quint64(rom_.bytes().size()))
        throw Error("Panel resource exceeds its envelope");
    return rom_.bytes().mid(at + 4, size);
}
QByteArray ScenePanels::textPayload(quint32 selector, QByteArray &entity, bool replaceNames) const {
    const auto directory = resource(0x18855fe), compressed = resource(u32(directory, 0));
    const quint32 size = u32(compressed, 0);
    if (size > 65536)
        throw Error("Panel text exceeds its decode budget");
    const auto text = decodeLzss(compressed.mid(4), size);
    const auto separator = QByteArray::fromHex("0d0a0d0a");
    int begin = 0, end = -1;
    for (int section = 1; section <= int(selector & 255); ++section) {
        end = text.indexOf(separator, begin);
        if (end < 0)
            throw Error("Panel text section is missing");
        if (section != int(selector & 255))
            begin = end + 4;
    }
    auto contents = text.mid(begin, end - begin);
    if (replaceNames) {
        for (int marker : {0x8d, 0x8e, 0x8f}) {
            const auto token =
                QByteArray(1, static_cast<char>(quint8(0x87))) + static_cast<char>(marker);
            if (!contents.contains(token))
                continue;
            const auto &name = marker == 0x8d ? subjectName_ : selectedName_;
            if (name.isNull())
                throw Error(marker == 0x8d ? "Army help requires the current scene subject's name"
                                           : "Army help requires the selected name");
            if (name.size() > 63 || name.contains(char(0)))
                throw Error("Invalid Army help name");
            contents.replace(token, name);
        }
    }
    if (contents.size() > 0x4fe)
        throw Error("Panel text exceeds its native storage");
    QByteArray p(0x604, 0);
    p.replace(0, contents.size(), contents);
    put8(p, 0x5f3, 0x17);
    put8(p, 0x5f6, 15);
    put8(p, 0x5fe, 2);
    put32(p, 0x600, selector);
    if ((selector >> 16) == 2) {
        put8(p, 0x5f0, 6);
        put8(p, 0x5f6, 16);
    }
    int lines = 1;
    for (int at = 0; at < 0x500 && lines < 48;) {
        const auto c = u8(p, at), d = u8(p, at + 1);
        const bool single = c < 0x81 || (c >= 0xa0 && c < 0xe0) || c >= 0xfd;
        if ((c == 0x40 && d == 'n') || (c == 0x81 && d == 0x97)) {
            put8(p, at, 0);
            at += 2;
            put32(p, 0x530 + lines * 4, at);
            ++lines;
        } else if ((c == 0x40 && d == 0x5c) || (c == 0x81 && d == 0x8f)) {
            put8(p, at, 0);
            put8(p, 0x5f7, 1);
            put8(entity, 0x22, 0);
            at += single ? 2 : 4;
        } else
            at += single ? 1 : 2;
    }
    put8(entity, 0x25, lines);
    put8(p, 0x5f4, lines);
    put8(p, 0x5f5, lines);
    return p;
}
void ScenePanels::createArmy(int slot, int preset) {
    checkSlot(slot);
    if (preset < 4 || preset > 24)
        throw Error("Hugo's Report panel preset must be in 4..24");
    if (report_) {
        report_->create(slot, preset);
        syncReport();
        return;
    }
    if (preset != 4 && preset != 5 && preset != 7 && preset != 13)
        throw Error(QString("Hugo's Report page %1 needs report records. Open a native RAM dump "
                            "from Hugo's Report in Save.")
                        .arg(preset));
    Entity e;
    e.identity = nextIdentity_;
    e.record = QByteArray(232, 0);
    const bool options = preset == 4 || preset == 7;
    const quint32 key = options ? (0x20400 | preset) : preset;
    const int32_t listStart[]{32, 94, 32, 94}, listEnd[]{32, 94, 120, 160};
    const int32_t help[]{24, 19, 292, 80}, badgeStart[]{288, 96, 288, 118},
        badgeEnd[]{194, 96, 288, 118};
    const auto start = options ? listStart : preset == 5 ? help : badgeStart;
    const auto end = options ? listEnd : preset == 5 ? help : badgeEnd;
    lordly_panel_initialize(bytes(e.record), options ? 0x400 : 0, 0, start, end);
    if (preset == 13) {
        e.payload = QByteArray(0x604, 0);
        put32(e.payload, 0x600, key);
        QByteArray encoded;
        for (char ch : reportClock_) {
            if (ch == ':')
                encoded.append("\x81\x46", 2);
            else {
                encoded.append('\x82');
                encoded.append(char(0x4f + ch - '0'));
            }
        }
        e.payload.replace(0, encoded.size(), encoded);
        put8(e.payload, 0x5f4, 1);
        put8(e.payload, 0x5f5, 1);
        put8(e.payload, 0x5f6, 17);
    } else {
        e.payload = textPayload(options ? key : 13, e.record);
        put32(e.payload, 0x600, key);
        put8(e.payload, 0x5f6, 17);
        if (options) {
            put8(e.record, 0x24, 0xfe);
            if (!armyFlag_ && u8(e.payload, 0x5f4)) {
                put8(e.payload, 0x5f4, u8(e.payload, 0x5f4) - 1);
                put8(e.payload, 0x5f1, 1);
                put8(e.record, 0x25, u8(e.payload, 0x5f4));
            }
            put32(e.record, 0x48, 94 + 17 * u8(e.payload, 0x5f4) + 8);
        }
    }
    release(slot);
    owners_[slot] = Owner{key, e.identity};
    ++nextIdentity_;
    if (options)
        entities_.push_back(std::move(e));
    else
        entities_.prepend(std::move(e));
}
void ScenePanels::supplyReportClock(int hours, int minutes, int seconds) {
    if (hours >= 100) {
        hours = 99;
        minutes = 59;
        seconds = 59;
    }
    if (hours < 0 || minutes < 0 || minutes >= 60 || seconds < 0 || seconds >= 60)
        throw Error("Invalid Hugo's Report play time");
    reportClock_ = QString("%1:%2:%3")
                       .arg(hours, 2, 10, QChar('0'))
                       .arg(minutes, 2, 10, QChar('0'))
                       .arg(seconds, 2, 10, QChar('0'))
                       .toLatin1();
}
void ScenePanels::setReportArtwork(const QByteArray &portrait) {
    // Report initialization (0028ADF4) selects child 19 of the title archive
    // and the ordinary portrait for identity 125.
    const auto directory = resource(0x1890c90);
    const auto packed = resource(u32(directory, 19 * 4));
    const auto size = u32(packed, 0);
    if (size < 8 || size > 0x200000)
        throw Error("Invalid Hugo's Report background allocation");
    const auto image = decodeN64Image(decodeLzss(packed.mid(4), size));
    if (image.width != 320 || image.height != 240)
        throw Error("Invalid Hugo's Report background dimensions");
    reportBackground_ = QImage(reinterpret_cast<const uchar *>(image.rgba.constData()), 320, 240,
                               320 * 4, QImage::Format_RGBA8888)
                            .copy();
    reportPortrait_ = AvatarArtwork::render(portrait);
    reportArt_ = std::make_shared<SceneReportArt>(rom_);
}
void ScenePanels::replaceArmyHelp(int slot, int section) {
    checkSlot(slot);
    if (report_) {
        report_->help(slot, section);
        syncReport();
        return;
    }
    if (!owners_[slot])
        throw Error("Army help needs an open panel in its target slot");
    for (auto &e : entities_)
        if (e.identity == owners_[slot]->entity) {
            const auto id = u32(e.payload, 0x600);
            auto next = textPayload(quint8(section + 13), e.record, true);
            // func_00296754 replaces the text and its line table in the existing panel.
            e.payload.replace(0, 0x5f0, next.first(0x5f0));
            put8(e.payload, 0x5f4, u8(next, 0x5f4));
            put8(e.payload, 0x5f5, u8(next, 0x5f5));
            put32(e.payload, 0x600, id);
            return;
        }
    throw Error("Army help target has closed");
}
void ScenePanels::supplyArmySubject(int subject, const QMap<int, QByteArray> &names,
                                    QByteArray selected) {
    if (subject == 0xdc)
        subject = 0x6d;
    if (subject == 0xdd)
        subject = 0x63;
    QByteArray result = names.value(subject);
    if (subject == 0x51 && result.isNull()) {
        result = names.value(0x52);
        if (result.isNull())
            result = names.value(0x53);
    }
    if (subject == 0x4d || subject == 0x64) {
        const auto start = subject == 0x4d ? 0x29a070 : 0x29a078;
        const auto end = rom_.bytes().indexOf(char(0), start);
        if (end < start || end - start > 63)
            throw Error("Army help subject has no bounded retail name");
        result = rom_.bytes().mid(start, end - start);
    }
    supplyArmyNames(result, std::move(selected));
}
void ScenePanels::closeArmy(int slot, bool immediate) {
    checkSlot(slot);
    if (report_) {
        report_->close(slot, immediate);
        syncReport();
        return;
    }
    if (query(slot) < -4)
        return;
    for (auto it = entities_.begin(); it != entities_.end(); ++it)
        if (it->identity == owners_[slot]->entity && u8(it->payload, 0x5f0) != 3) {
            if (immediate)
                entities_.erase(it);
            else {
                lordly_panel_close(bytes(it->record));
                put8(it->payload, 0x5f0, 3);
            }
            return;
        }
}
void ScenePanels::advanceArmy(quint16 action, quint16 direction) {
    if (report_) {
        report_->advance(action, direction);
        syncReport();
        return;
    }
    audio_.clear();
    if (!entities_.isEmpty()) {
        auto &e = entities_.last();
        const int key = u32(e.payload, 0x600);
        const auto owner = std::find_if(owners_.begin(), owners_.end(), [&](const auto &o) {
            return o && o->selector == quint32(key);
        });
        if (owner != owners_.end() && (key & 255) == 4) {
            int selected = qint8(u8(e.record, 0x22)), previous = qint8(u8(e.record, 0x24));
            auto &status = (*owner)->status;
            status = selected == previous ? selected : -1;
            const int phase = u8(e.payload, 0x5f0);
            if (phase == 4 && armyHandshake_ == 2) {
                armyHandshake_ = 0;
                put8(e.payload, 0x5f0, 6);
            }
            if (phase == 3) {
                lordly_panel_close(bytes(e.record));
                put8(e.payload, 0x5f0, 4);
            }
            if (phase == 6 && u16(e.record, 0x18) == 255) {
                if (armyHandshake_ == 1) {
                    put8(e.payload, 0x5f0, 4);
                } else if (action & 0xd000) {
                    status = (action & 0x8000)   ? selected + !armyFlag_
                             : (action & 0x4000) ? previous
                                                 : 20;
                    if ((action & 0xc000) == 0x4000)
                        put8(e.record, 0x22, quint8(previous));
                    if (action & 0xc000)
                        audio_ << (action & 0x8000 ? 3 : 13);
                    armyHandshake_ = 5;
                    put8(e.payload, 0x5f0, 4);
                } else {
                    const int count = u8(e.record, 0x25);
                    const int next = (direction & 0x800) ? std::max(0, selected - 1)
                                     : (direction & 0x400) && selected + 1 < count ? selected + 1
                                                                                   : selected;
                    if (next != selected) {
                        put8(e.record, 0x22, next);
                        audio_ << 2;
                    }
                }
            }
        }
    }
    for (auto it = entities_.begin(); it != entities_.end();) {
        if (lordly_panel_animate(bytes(it->record)))
            it = entities_.erase(it);
        else
            ++it;
    }
}
void ScenePanels::syncReport() {
    owners_ = {};
    entities_.clear();
    audio_ = report_->sounds();
    for (const auto &slot : report_->slotsInUse())
        owners_[slot.index] = Owner{quint32(slot.key), slot.panel, slot.status};
    for (const auto &p : report_->panels()) {
        Entity e;
        e.identity = p.address;
        e.record = p.record;
        e.payload = p.content;
        entities_ << std::move(e);
    }
}
bool ScenePanels::waitingForInput() const {
    if (entities_.isEmpty())
        return false;
    const auto &top = entities_.last();
    if (top.payload.isEmpty())
        return false;
    const int state = u8(top.payload, 0x5f0);
    if (top.oathChoice)
        return state == 6 && u16(top.record, 0x18) == 255 && !u16(top.record, 0x28);
    if (top.oathGiftPanel || top.reward)
        return state == 0 && u16(top.record, 0x18) == 255 && !u16(top.record, 0x28);
    if ((u32(top.payload, 0x600) & 255) == 33)
        return state == 0 && u16(top.record, 0x18) == 255;
    return false;
}
void ScenePanels::create(int slot, int preset, int width, int height, std::optional<quint16> eventReward) {
    checkSlot(slot);
    const bool isOathQuestion = (preset >= 25 && preset <= 30) || (preset >= 40 && preset <= 45);
    const bool isOathElement = preset == 32;
    const bool isOathGifts = preset == 31;
    const bool isSingleReward = preset == 34 || preset == 35 || preset == 36;
    if (preset != 33 && preset != 3 && preset != 1 && preset != 2 &&
        !isSingleReward && !isOathQuestion && !isOathElement && !isOathGifts)
        throw Error("This panel preset is not implemented");
    if (width < 1 || height < 1 || width > 2048 || height > 2048)
        throw Error("Invalid panel image dimensions");
    rom_.requireSupported();
    if (rom_.revision())
        throw Error("Map panels currently require US revision zero");
    if (isOathQuestion || isOathElement) {
        QVector<QByteArray> words;
        int qIndex = -2;
        if (isOathElement) {
            words = {"swift wind", "raging flame", "solid earth", "serene water"};
        } else {
            if (!oath_)
                oath_ = GraduationOath::load(rom_);
            if (!oath_->available())
                throw Error("Graduation Oath data requires a US revision zero ROM");
            qIndex = preset <= 30 ? (preset - 25) : (6 + (preset - 40));
            if (qIndex < 0 || qIndex >= oath_->questionCount())
                throw Error("Graduation Oath question preset exceeds configured question count");
            for (const auto &opt : oath_->question(qIndex).options)
                words << opt.text.toLatin1();
            if (oathScores_.size() != oath_->archetypeCount())
                oathScores_.fill(0, oath_->archetypeCount());
        }
        const int cnt = int(words.size());
        Entity e;
        e.identity = nextIdentity_;
        e.oathChoice = true;
        e.oathQuestion = qIndex;
        e.record = QByteArray(232, 0);
        int maxLen = 0;
        for (const auto &w : words) maxLen = std::max(maxLen, int(w.size()));
        int left = 110, right = 210, top = 100, bottom = 210;
        if (isOathElement) {
            left = 100; right = 220; top = 100; bottom = 176;
        } else {
            const int boxH = cnt * 16 + 14;
            top = std::max(24, 210 - boxH);
            bottom = top + boxH;
            const int needW = std::max(100, 32 + maxLen * 7);
            const int half = std::min(144, needW / 2);
            left = std::max(16, 160 - half);
            right = std::min(304, 160 + half);
        }
        const int32_t initial[4]{left, bottom, right, bottom};
        const int32_t target[4]{left, top, right, bottom};
        lordly_panel_initialize(bytes(e.record), 0x1000,
                                isOathElement ? 0x80235a80 : 0x802359c0, initial, target);
        e.payload = QByteArray(0x604, 0);
        int cursor = 0;
        for (int i = 0; i < cnt; ++i) {
            const auto &w = words[i];
            if (cursor + w.size() + 1 > 0x500)
                throw Error("Choice panel text exceeds storage");
            e.payload.replace(cursor, w.size(), w);
            e.payload[cursor + w.size()] = char(0);
            put32(e.payload, 0x530 + i * 4, quint32(cursor));
            cursor += w.size() + 1;
        }
        put8(e.payload, 0x5f0, 6);
        put8(e.payload, 0x5f1, 0);
        put8(e.payload, 0x5f3, 0x17);
        put8(e.payload, 0x5f4, quint8(cnt));
        put8(e.payload, 0x5f5, quint8(cnt));
        put8(e.payload, 0x5f6, 16);
        put8(e.payload, 0x5fe, 2);
        put32(e.payload, 0x600, quint32(0x20000 + preset));
        put8(e.record, 0x22, 0);
        put8(e.record, 0x23, 0);
        put8(e.record, 0x24, 0xff);
        put8(e.record, 0x25, quint8(cnt));
        release(slot);
        owners_[slot] = Owner{u32(e.payload, 0x600), e.identity, -1};
        entities_.push_back(std::move(e));
        ++nextIdentity_;
        return;
    }
    if (isOathGifts) {
        if (!oath_)
            oath_ = GraduationOath::load(rom_);
        if (!oath_->available())
            throw Error("Graduation Oath data requires a US revision zero ROM");
        const int N = oath_->archetypeCount();
        if (oathScores_.size() != N)
            oathScores_.fill(0, N);
        // Exact func_002A4B44 ranking algorithm (4 rounds, -32 after winning, ties favor lower archetype index).
        struct RankSlot { int score; int id; };
        std::array<int, 4> order{0, 0, 0, 0};
        for (int round = 0; round < 4; ++round) {
            QVector<RankSlot> ranked(N);
            for (int a = 0; a < N; ++a)
                ranked[N - 1 - a] = {int(oathScores_[a]), a};
            for (int k = 0; k < round; ++k)
                ranked[N - 1 - order[k]].score -= 32;
            for (int i = 0; i < N - 1; ++i) {
                if (ranked[i].score > ranked[i + 1].score) {
                    std::swap(ranked[i], ranked[i + 1]);
                    i = -1;
                }
            }
            order[round] = ranked[N - 1].id;
        }
        QVector<quint16> rawIds;
        for (int r = 0; r < 4; ++r)
            for (quint16 id : oath_->rankGifts(order[r], r))
                if (id != GraduationOath::emptyGift && rawIds.size() < GraduationOath::maxTotalAwardedGifts)
                    rawIds << id;
        for (quint16 id : oath_->bonusGifts(order[0]))
            if (id != GraduationOath::emptyGift && rawIds.size() < GraduationOath::maxTotalAwardedGifts)
                rawIds << id;
        QMap<quint16, int> counts;
        for (quint16 id : rawIds)
            counts[id] += 1;

        Entity e;
        e.identity = nextIdentity_;
        e.oathGiftPanel = true;
        e.record = QByteArray(232, 0);
        const int32_t initial[4]{70, 206, 250, 206}, target[4]{70, 130, 250, 206};
        lordly_panel_initialize(bytes(e.record), 0x100, 0x802364cc, initial, target);
        e.payload = QByteArray(0x604, 0);
        for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
            QByteArray lbl;
            try {
                lbl = currentRewardBytes(it.key());
            } catch (const Error &) {
                lbl = QString("Item %1").arg(it.key()).toLatin1();
            }
            e.gifts.append(GiftEntry{it.key(), it.value(), std::move(lbl)});
        }
        const int total = int(e.gifts.size());
        put8(e.payload, 0x5f0, 0);
        put8(e.payload, 0x5f1, 0);
        put8(e.payload, 0x5f3, 23);
        put8(e.payload, 0x5f4, quint8(std::min(total, 4)));
        put8(e.payload, 0x5f5, quint8(total));
        put8(e.payload, 0x5f6, quint8(total));
        put8(e.payload, 0x5fe, 2);
        put32(e.payload, 0x600, 0x100);
        put8(e.record, 0x25, 1);
        if (!rewardFont_)
            rewardFont_ = std::make_shared<ScenePanelFont>(rom_, 3);
        release(slot);
        owners_[slot] = Owner{0x100, e.identity, -1};
        entities_.push_back(std::move(e));
        ++nextIdentity_;
        return;
    }
    if (isSingleReward) {
        const auto item = reward_ ? reward_ : eventReward;
        if (!item)
            throw Error("The reward depends on the parent event. Choose a preview reward to see its name and icon.");
        Entity e;
        e.identity = nextIdentity_;
        e.record = QByteArray(232, 0);
        const int32_t initial[4]{100, 155, 220, 155}, target[4]{100, 130, 220, 155};
        lordly_panel_initialize(bytes(e.record), 0x100, 0x802364cc, initial, target);
        e.reward = item;
        e.payload = QByteArray(0x604, 0);
        put8(e.payload, 0x5f3, 23);
        put8(e.payload, 0x5fe, 2);
        put32(e.payload, 0x600, 0x100);
        for (int at : {0x5f4, 0x5f5, 0x5f6})
            put8(e.payload, at, 1);
        put8(e.record, 0x25, 1);
        QByteArray data(56, 0);
        put16(data, 0, *item);
        put16(data, 2, 0xffff);
        e.rewardLabel = currentRewardBytes(*item);
        if (!rewardFont_)
            rewardFont_ = std::make_shared<ScenePanelFont>(rom_, 3);
        release(slot);
        owners_[slot] = Owner{0x100, e.identity, 0, std::move(data)};
        entities_.push_back(std::move(e));
        ++nextIdentity_;
        return;
    }
    Entity e;
    e.identity = nextIdentity_;
    e.record = QByteArray(232, 0);
    const int32_t initial[4] = {preset == 33 ? 160 : 100, preset == 33 ? 120 : 100,
                                preset == 33 ? 160 : 110, preset == 33 ? 120 : 110};
    const bool small = width < 281 && height < 191;
    const int32_t target[4] = {preset == 33 ? 39 : 70, 80, preset == 33 ? 281 : 250,
                               preset == 33 ? (small ? 118 : 135) : 120};
    lordly_panel_initialize(bytes(e.record), preset == 3 ? 0x1000 : 0x100,
                            preset == 3 ? 0x8017ec84 : 0x8017c584, initial, target);
    const quint32 selector = preset == 33  ? (small ? 0x113 : 0x112)
                             : preset == 3 ? 0x21003
                                           : 0x10100U + quint32(preset);
    e.payload = textPayload(selector, e.record);
    if (preset == 33)
        put32(e.payload, 0x600, 0x121);
    if (preset == 3)
        put8(e.record, 0x24, 0xfe);
    // Validate/decode before replacing a live owner.
    if (preset == 3 && owners_[slot]) {
        const auto old = owners_[slot]->entity;
        entities_.removeIf([old](const Entity &e) { return e.identity == old; });
    }
    release(slot);
    owners_[slot] = Owner{u32(e.payload, 0x600), e.identity};
    entities_.push_back(std::move(e));
    ++nextIdentity_;
}
void ScenePanels::release(int slot) {
    if (report_) {
        if (slot != -1)
            checkSlot(slot);
        report_->release(slot);
        syncReport();
        return;
    }
    if (slot == -1) {
        owners_ = {};
        return;
    }
    checkSlot(slot);
    if (!owners_[slot])
        return;
    // Native 283748 releases only the script owner/resources. The shared entity
    // list has an independent lifetime, including panels still on screen.
    owners_[slot].reset();
}
int ScenePanels::query(int slot) const {
    checkSlot(slot);
    if (!owners_[slot])
        return -5;
    const auto &owner = *owners_[slot];
    for (const auto &e : entities_)
        // ROM283700..283718 matches the nested preset selector, not the
        // retained entity pointer. Another attached copy keeps this owner live.
        if (!e.payload.isEmpty() && u32(e.payload, 0x600) == owner.selector)
            return owner.status;
    return -6;
}
void ScenePanels::child(Entity &parent) {
    Entity e;
    e.identity = nextIdentity_++;
    e.parent = parent.identity;
    e.record = QByteArray(232, 0);
    const int right = qint32(u32(parent.record, 0x44)), bottom = qint32(u32(parent.record, 0x48));
    const int32_t initial[4] = {right - 12, bottom - 8, right - 4, bottom + 8},
                  target[4] = {right - 62, bottom - 16, right - 4, bottom + 16};
    lordly_panel_initialize(bytes(e.record), 4, 0x8017eae8, initial, target);
    put8(e.record, 0x22, u8(parent.record, 0x22));
    put8(e.record, 0x23, u8(parent.record, 0x22));
    put8(e.record, 0x24, 1);
    put8(e.record, 0x25, 2);
    entities_.push_back(std::move(e));
}
void ScenePanels::advance(quint16 action, quint16 direction) {
    audio_.clear();
    if (entities_.isEmpty())
        return;
    int parentIndex = entities_.size() - 1;
    if (entities_.last().parent)
        for (int i = entities_.size() - 1; i >= 0; --i)
            if (u16(entities_[i].record, 0x16) & 0x100) {
                parentIndex = i;
                break;
            }
    auto &parent = entities_[parentIndex];
    if (parent.payload.isEmpty())
        return;
    auto owner = std::find_if(owners_.begin(), owners_.end(), [&](const auto &o) {
        return o && o->selector == u32(parent.payload, 0x600);
    });
    if (owner == owners_.end())
        return;
    auto &status = (*owner)->status;
    status = -1;
    const int state = u8(parent.payload, 0x5f0);
    if (parent.oathChoice) {
        if (state == 6 && u16(parent.record, 0x18) == 255) {
            const int count = std::max(1, int(qint8(u8(parent.record, 0x25))));
            const int before = qBound(0, int(qint8(u8(parent.record, 0x22))), count - 1);
            if (action & 0x8000) {
                if (parent.oathQuestion == -2) {
                    static constexpr const char *kElements[4] = {
                        "swift wind", "raging flame", "solid earth", "serene water"};
                    lastOathWord_ = QByteArray(kElements[qBound(0, before, 3)]);
                } else if (oath_ && parent.oathQuestion >= 0 &&
                           parent.oathQuestion < oath_->questionCount()) {
                    const auto &opts = oath_->question(parent.oathQuestion).options;
                    if (before >= 0 && before < opts.size()) {
                        lastOathWord_ = opts[before].text.toLatin1();
                        if (oathScores_.size() != oath_->archetypeCount())
                            oathScores_.fill(0, oath_->archetypeCount());
                        for (int a = 0; a < oathScores_.size() && a < opts[before].scores.size(); ++a)
                            oathScores_[a] = quint16(oathScores_[a] + opts[before].scores[a]);
                    }
                }
                audio_ << 3;
                status = 0;
                put8(parent.payload, 0x5f0, 3);
            } else if (action & 0x4000) {
                audio_ << 1;
            } else if (direction & 0x800) {
                const int next = (before - 1 + count) % count;
                put8(parent.record, 0x22, quint8(next));
                audio_ << 2;
            } else if (direction & 0x400) {
                const int next = (before + 1) % count;
                put8(parent.record, 0x22, quint8(next));
                audio_ << 2;
            }
        } else if (state == 3) {
            lordly_panel_close(bytes(parent.record));
            put8(parent.payload, 0x5f0, 4);
        }
    } else if (parent.oathGiftPanel) {
        if (!state && !u16(parent.record, 0x28)) {
            const int top = u8(parent.payload, 0x5f1);
            const int vis = u8(parent.payload, 0x5f4);
            const int total = int(parent.gifts.size());
            if ((direction & 0x800) && top > 0) {
                put8(parent.payload, 0x5f1, quint8(top - 1));
                audio_ << 2;
            } else if ((direction & 0x400) && top + vis < total) {
                put8(parent.payload, 0x5f1, quint8(top + 1));
                audio_ << 2;
            } else if (top + vis < total && (action & 0x8000)) {
                audio_ << 3;
                put8(parent.payload, 0x5f1, quint8(top + vis));
            } else if (action & 0xc000) {
                audio_ << 0x19;
                put8(parent.payload, 0x5f0, 3);
                status = -2;
            }
        } else if (state == 3) {
            lordly_panel_close(bytes(parent.record));
            put8(parent.payload, 0x5f0, 4);
        }
    } else if (parent.reward) {
        if (!state && !u16(parent.record, 0x28) && (action & 0xc000)) {
            audio_ << 0x19;
            put8(parent.payload, 0x5f0, 3);
            status = -2;
        } else if (state == 3) {
            lordly_panel_close(bytes(parent.record));
            put8(parent.payload, 0x5f0, 4);
        }
    } else if ((u32(parent.payload, 0x600) & 255) == 33) {
        if (!state && u16(parent.record, 0x18) == 255 && (action & 0xff3f)) {
            audio_ << 3;
            put8(parent.payload, 0x5f0, 3);
            status = 0;
        } else if (state == 3) {
            lordly_panel_close(bytes(parent.record));
            put8(parent.payload, 0x5f0, 4);
        }
    } else if (!state && u8(parent.payload, 0x5f7))
        put8(parent.payload, 0x5f0, 5);
    else if (state == 5) {
        put8(parent.payload, 0x5f0, 6);
        child(parent);
    } else if (state == 6 && u16(parent.record, 0x18) == 255 && !u16(parent.record, 0x28)) {
        auto &select = entities_.last().parent ? entities_.last() : parent;
        const int before = qint8(u8(select.record, 0x22));
        if ((action & 0x8000) || ((action & 0x4000) && qint8(u8(select.record, 0x24)) != -1)) {
            if (action & 0x8000) {
                status = before;
                audio_ << (select.parent && before ? 1 : 6);
            } else {
                status = qint8(u8(select.record, 0x24));
                put8(select.record, 0x22, quint8(status));
                audio_ << 1;
            }
            lordly_panel_close(bytes(select.record));
            if (&select != &parent)
                lordly_panel_close(bytes(parent.record));
            put8(parent.payload, 0x5f0, 3);
        } else {
            int selected = before;
            if (direction & 0x800)
                selected = qMax(0, before - 1);
            else if (direction & 0x400)
                selected = qMin(int(qint8(u8(select.record, 0x25))) - 1, before + 1);
            put8(select.record, 0x22, quint8(selected));
            if (before != selected)
                audio_ << 2;
        }
    }
    for (auto it = entities_.begin(); it != entities_.end();)
        if (lordly_panel_animate(bytes(it->record)))
            it = entities_.erase(it);
        else
            ++it;
}
QImage ScenePanels::render() const {
    QImage result(320, 240, QImage::Format_RGBA8888);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    const bool reportScreen = !reportBackground_.isNull();
    if (reportScreen && (!report_ || report_->backgroundVisible()))
        painter.drawImage(0, 0, reportBackground_);
    QFont font("Consolas");
    font.setPixelSize(11);
    painter.setFont(font);
    for (const auto &e : entities_) {
        const auto &r = e.record;
        const int alpha = u16(r, 0x18);
        if (!alpha)
            continue;
        const int left = qint32(u32(r, 0x2c)), top = qint32(u32(r, 0x30)),
                  right = qint32(u32(r, 0x34)), bottom = qint32(u32(r, 0x38));
        painter.save();
        painter.setOpacity(alpha / 255.);
        const auto kind = e.payload.isEmpty() ? 0 : u32(e.payload, 0x600);
        const int preset = kind & 255;
        const QRect box(left, top, right - left, bottom - top);
        const bool front = e.identity == entities_.last().identity;
        if (reportArt_)
            reportArt_->frame(painter, box, preset, r, front);
        else {
            painter.setPen(QColor(213, 220, 244));
            painter.setBrush(QColor(27, 35, 62));
            painter.drawRect(box);
        }
        painter.setClipRect(QRect(left + 1, top + 1, right - left - 2, bottom - top - 2));
        painter.setPen(reportScreen ? Qt::black : Qt::white);
        const bool pagedList = reportScreen && ((kind & 255) == 6 || (kind & 255) == 11);
        const bool option = u32(r, 8) == 0x8017ec84 || (kind & 0xfffffffc) == 0x20404 || pagedList || e.oathChoice;
        auto drawLine = [&](const QByteArray &text, int x, int y) {
            if (reportArt_)
                reportArt_->line(painter, text, {x, y});
            else
                painter.drawText(QPoint(x, y + 10), label(text));
        };
        if (e.oathGiftPanel) {
            const int start = u8(e.payload, 0x5f1);
            const int vis = u8(e.payload, 0x5f4);
            for (int row = 0; row < vis; ++row) {
                const int idx = start + row;
                if (idx >= e.gifts.size())
                    break;
                const auto &g = e.gifts[idx];
                const int y = top + 4 + row * 17;
                if (artwork_ && (g.itemId & 0x1ff))
                    painter.drawImage(QPoint(left + 4, y), artwork_->image(g.itemId));
                else {
                    const auto icon = icons_.image(g.itemId);
                    painter.drawImage(QPoint(left + 4, y),
                                      QImage(reinterpret_cast<const uchar *>(icon.rgba.constData()),
                                             16, 16, QImage::Format_RGBA8888));
                }
                rewardFont_->line(painter, g.label, {left + 26, y});
                if (g.count > 1) {
                    const QByteArray qty = QString(" x%1").arg(qMin(g.count, 99)).toLatin1();
                    rewardFont_->line(painter, qty, {left + 116, y});
                }
            }
            if (start + vis < e.gifts.size()) {
                const int ax = right - 14, ay = bottom - 12;
                painter.setPen(Qt::NoPen);
                painter.setBrush(Qt::white);
                painter.drawPolygon(QPolygon{{ax, ay}, {ax + 8, ay}, {ax + 4, ay + 6}});
            }
        } else if (e.reward) {
            if (artwork_ && (*e.reward & 0x1ff))
                painter.drawImage(QPoint(left + 4, top + 4), artwork_->image(*e.reward));
            else {
                const auto icon = icons_.image(*e.reward);
                painter.drawImage(QPoint(left + 4, top + 4),
                                  QImage(reinterpret_cast<const uchar *>(icon.rgba.constData()), 16,
                                         16, QImage::Format_RGBA8888));
            }
            // Native content callback2A54A8 places the text22 pixels after the icon.
            rewardFont_->line(painter, e.rewardLabel, {left + 26, top + 4});
        } else if (e.parent) {
            for (int i = 0; i < 2; ++i) {
                painter.drawText(QPoint(left + 21, top + (i ? 14 : 2) + 10),
                                 confirmationChoice(rom_, i));
            }
        } else
            for (int i = 0; i < u8(e.payload, 0x5f4); ++i) {
                const int line = u8(e.payload, 0x5f1) + i;
                if (line >= u8(e.payload, 0x5f5))
                    continue;
                // The list callback 002971B4 draws relative pointers which the
                // page provider rewrites as the player scrolls.
                const int index = pagedList ? i : line;
                if (index >= 48)
                    throw Error("Panel line index exceeds its pointer table");
                const int at = u32(e.payload, 0x530 + index * 4);
                if (at < 0 || at >= 0x500)
                    throw Error("Panel line exceeds its text storage");
                int end = at;
                while (end < 0x500 && u8(e.payload, end))
                    ++end;
                if (end == 0x500)
                    throw Error("Panel line has no terminator");
                auto dx = option ? 24 : qint16(u16(e.payload, 0x5f8)) + 6;
                auto dy = option ? (e.oathChoice ? 6 : 4) : qint16(u16(e.payload, 0x5fa)) + 5;
                if (reportScreen) {
                    if (option) {
                        dx = 22;
                        dy = 6;
                    }
                    if (preset == 5) {
                        dx = 8;
                        dy = 5;
                    }
                    if (preset == 13) {
                        dx = 4;
                        dy = 4;
                    }
                }
                drawLine(e.payload.mid(at, end - at), left + dx,
                         top + dy + i * u8(e.payload, 0x5f6));
            }
        if (reportScreen && (kind & 255) == 5)
            painter.drawImage(right - 48, top + 5, reportPortrait_);
        if (reportArt_ && !e.payload.isEmpty()) {
            painter.setClipping(false);
            const int pageFrame = report_ && front ? report_->pageIndicatorFrame() : 0;
            reportArt_->decorations(painter, box, preset, r, e.payload, pagedList, pageFrame);
        } else if (e.parent || option) {
            const int selected = pagedList ? int(u8(e.payload, 0x5fc)) - u8(e.payload, 0x5f1)
                                           : qint8(u8(r, 0x22)),
                      x = left + (e.parent ? 1 : 3),
                      y = top + (e.parent ? (selected & 1) * 14 + 4
                                          : selected * u8(e.payload, 0x5f6) + 6);
            painter.setPen(Qt::NoPen);
            painter.setBrush(reportScreen ? Qt::black : Qt::white);
            painter.drawPolygon(QPolygon{{x, y}, {x + 7, y + 4}, {x, y + 8}});
        }
        painter.restore();
    }
    return result;
}
} // namespace lordly
