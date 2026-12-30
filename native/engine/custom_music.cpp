#include "engine/custom_music.h"
#include "engine/shiftable_manifest.h"
#include <QJsonArray>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace lordly {
namespace {

constexpr char kStreamMagic[8] = {'L', 'C', 'B', 'G', 'M', '0', '0', '1'};
constexpr int kStreamHeaderBytes = 32;

void appendU32Be(QByteArray &b, quint32 v) {
    char tmp[4];
    qToBigEndian<quint32>(v, tmp);
    b.append(tmp, 4);
}

void appendU16Be(QByteArray &b, quint16 v) {
    char tmp[2];
    qToBigEndian<quint16>(v, tmp);
    b.append(tmp, 2);
}

void padTo(QByteArray &b, int align, char fill = 0) {
    while (b.size() % align)
        b.append(fill);
}

void appendVarDur(QByteArray &out, int dur) {
    if (dur < 128) {
        out.append(char(dur));
    } else {
        out.append(char(0x80 | ((dur >> 8) & 0x7F)));
        out.append(char(dur & 0xFF));
    }
}

// Builds a minimal native libmus v2.15 trigger song that starts wave 0 (mono)
// or wave 0 L + wave 1 R (stereo) at note 48 (0x30) and sustains indefinitely
// (or for exact durationMs when loop == false) without retriggering.
QByteArray buildStreamTriggerSong(bool stereo, bool loop, int durationMs) {
    const int count = stereo ? 2 : 1;

    // Master track: tempo 120 BPM (96 libmus ticks/sec = 48 PPQN), infinite rest loop or finite duration.
    QByteArray master;
    master.append(char(0x85)); // tempo
    master.append(char(120));  // 120 BPM
    if (loop) {
        master.append(char(0x95)); // loop start
        master.append(char(0xFF)); // infinite
        master.append(char(0x60)); // rest
        master.append(char(0x00)); // vel
        appendVarDur(master, 16128);
        master.append(char(0x96)); // loop end
    } else {
        int ticks = std::max(48, int(std::ceil(double(durationMs) * 0.096)) + 48);
        while (ticks > 0) {
            const int chunk = std::min(ticks, 16128);
            master.append(char(0x60));
            master.append(char(0x00));
            appendVarDur(master, chunk);
            ticks -= chunk;
        }
        master.append(char(0x80)); // stop
    }

    auto makeChannel = [&](int waveIdx, quint8 panByte) -> QByteArray {
        QByteArray ch;
        ch.append(char(0x81));
        ch.append(char(waveIdx));
        ch.append(char(0x9C));
        ch.append(char(panByte));
        ch.append(char(0xA6));
        ch.append(char(127));
        // Flat full-volume ADSR envelope (all durations >= 1 to prevent divide-by-zero).
        ch.append(char(0x84));
        ch.append(char(1));
        ch.append(char(127));
        ch.append(char(1));
        ch.append(char(127));
        ch.append(char(1));
        ch.append(char(127));
        ch.append(char(1));
        if (loop) {
            // Trigger note 48 once, then hold envelope (0x91) & suppress retrigger (0x93) forever.
            ch.append(char(0x30)); // note 48
            ch.append(char(0x7F)); // vel 127
            appendVarDur(ch, 16128);
            ch.append(char(0x91)); // env hold ON
            ch.append(char(0x93)); // trigger OFF (no retrigger)
            ch.append(char(0x95)); // loop start
            ch.append(char(0xFF)); // infinite
            ch.append(char(0x30));
            ch.append(char(0x7F));
            appendVarDur(ch, 16128);
            ch.append(char(0x96)); // loop end
        } else {
            int ticks = std::max(48, int(std::ceil(double(durationMs) * 0.096)) + 24);
            const int first = std::min(ticks, 16128);
            ch.append(char(0x30));
            ch.append(char(0x7F));
            appendVarDur(ch, first);
            ticks -= first;
            if (ticks > 0) {
                ch.append(char(0x91));
                ch.append(char(0x93));
                while (ticks > 0) {
                    const int chunk = std::min(ticks, 16128);
                    ch.append(char(0x30));
                    ch.append(char(0x7F));
                    appendVarDur(ch, chunk);
                    ticks -= chunk;
                }
            }
            ch.append(char(0x80)); // stop
        }
        return ch;
    };

    QVector<QByteArray> chStreams;
    if (stereo) {
        chStreams.append(makeChannel(0, 0x00)); // Hard Left (pan = 0)
        chStreams.append(makeChannel(1, 0xFE)); // Hard Right (pan = 127)
    } else {
        chStreams.append(makeChannel(0, 0x80)); // Center (pan = 64)
    }

    const quint32 channelsOff = 0x30U;
    const quint32 volumesOff = channelsOff + quint32(count * 4);
    const quint32 pitchOff = volumesOff + quint32(count * 4);
    const quint32 waveOff = (pitchOff + quint32(count * 4) + 3U) & ~3U;
    const quint32 masterOff = (waveOff + quint32(count * 2) + 3U) & ~3U;

    QByteArray song(int(masterOff), 0);
    put32(song, 0x00, 0x00000215U);
    put32(song, 0x04, quint32(count));
    put32(song, 0x08, quint32(count));
    put32(song, 0x0C, channelsOff);
    put32(song, 0x10, volumesOff);
    put32(song, 0x14, pitchOff);
    put32(song, 0x18, 0U);
    put32(song, 0x1C, 0U);
    put32(song, 0x20, waveOff);
    put32(song, 0x24, masterOff);
    put32(song, 0x28, 0U);
    for (int i = 0; i < count; ++i)
        put16(song, int(waveOff) + i * 2, quint16(i));

    song.append(master);
    for (int i = 0; i < count; ++i) {
        put32(song, int(channelsOff) + i * 4, quint32(song.size()));
        song.append(chStreams[i]);
    }
    padTo(song, 16, 0);
    return song;
}

// Computes PtrTablesV2 basenote & detune byte so note 48 (0x30) plays back at exact sampleRate
// on OB64's 32000 Hz audio DAC (verified from tu_00012530.c:412 & 741).
std::pair<quint8, quint8> rateToPtrTablesPitch(int sampleRate) {
    const double semis = 12.0 * std::log2(double(sampleRate) / 32000.0);
    // Target: 48 + (s8)(basenote - 48) + ((s8)detune)/100.0 == semis
    // => key + detune/100.0 == semis - 48
    const double needed = semis - 48.0;
    const int key = int(std::round(needed));
    const int detune = std::clamp(int(std::llround((needed - double(key)) * 100.0)), -127, 127);
    const quint8 basenote = quint8((key + 48) & 0xFF);
    return {basenote, quint8(detune & 0xFF)};
}

} // namespace

QJsonObject CustomTrackEntry::romComparableJson() const {
    return QJsonObject{
        {"name", name},
        {"kind", kind == CustomTrackKind::VadpcmStream ? "vadpcmStream" : "libmusMidi"},
        {"volume", volume},
        {"sampleRate", sampleRate},
        {"stereo", stereo},
        {"loop", loop},
        {"loopStartMs", loopStartMs},
        {"loopEndMs", loopEndMs},
        {"durationMs", durationMs},
        {"payload", QString::fromLatin1(payload.toBase64())}};
}

QJsonObject CustomTrackEntry::json() const {
    auto obj = romComparableJson();
    if (kind == CustomTrackKind::LibmusMidi && !midiSource.isEmpty())
        obj["midiSource"] = QString::fromLatin1(midiSource.toBase64());
    if (kind == CustomTrackKind::LibmusMidi && !midiTweaks.isEmpty())
        obj["midiTweaks"] = midiTweaks;
    return obj;
}

CustomTrackEntry CustomTrackEntry::fromJson(int slot, const QJsonObject &obj) {
    if (slot < 0 || slot >= CustomMusicLibrary::maxSlots)
        throw Error("Custom music track slot must be between 0 and 127");
    CustomTrackEntry e;
    e.slot = slot;
    e.name = obj["name"].toString().trimmed();
    if (e.name.isEmpty())
        e.name = QString("Custom Track %1").arg(slot);
    const QString k = obj["kind"].toString();
    if (k == "vadpcmStream")
        e.kind = CustomTrackKind::VadpcmStream;
    else if (k == "libmusMidi")
        e.kind = CustomTrackKind::LibmusMidi;
    else
        throw Error("Unsupported custom music track kind: " + k);
    e.volume = std::clamp(obj["volume"].toInt(100), 0, 150);
    e.sampleRate = obj["sampleRate"].toInt(22050);
    e.stereo = obj["stereo"].toBool(true);
    e.loop = obj["loop"].toBool(true);
    e.loopStartMs = std::max(0, obj["loopStartMs"].toInt(0));
    e.loopEndMs = std::max(0, obj["loopEndMs"].toInt(0));
    e.durationMs = std::max(0, obj["durationMs"].toInt(0));
    const auto decoded = QByteArray::fromBase64Encoding(
        obj["payload"].toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
    if (decoded.decodingStatus != QByteArray::Base64DecodingStatus::Ok || decoded.decoded.isEmpty())
        throw Error(QString("Corrupt or empty custom music payload on slot %1").arg(slot));
    e.payload = decoded.decoded;
    if (e.kind == CustomTrackKind::VadpcmStream) {
        (void)CustomMusicLibrary::unpackStream(e.payload);
    } else if (e.payload.size() < 48 || u32(e.payload, 0) != 0x00000215U || e.payload.size() > 40960) {
        throw Error(QString("Invalid libmus v2.15 song binary on slot %1").arg(slot));
    }
    if (e.kind == CustomTrackKind::LibmusMidi) {
        if (obj["midiSource"].isString() && !obj["midiSource"].toString().isEmpty()) {
            const auto srcDecoded = QByteArray::fromBase64Encoding(
                obj["midiSource"].toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
            if (srcDecoded.decodingStatus != QByteArray::Base64DecodingStatus::Ok)
                throw Error(QString("Corrupt MIDI source data on slot %1").arg(slot));
            e.midiSource = srcDecoded.decoded;
        }
        if (obj["midiTweaks"].isObject())
            e.midiTweaks = obj["midiTweaks"].toObject();
    }
    return e;
}

QByteArray CustomMusicLibrary::packStream(const VadpcmEncoded &left, const VadpcmEncoded *right,
                                          int sampleRate, bool loop, int durationMs) {
    const bool stereo = (right != nullptr);
    const int waveCount = stereo ? 2 : 1;
    const auto [basenoteByte, detuneByte] = rateToPtrTablesPitch(sampleRate);

    // Build PtrTablesV2 header + ALWaveTable[waveCount] + ALADPCMBook + ALADPCMLoop[waveCount] + MusSong.
    // All pointers are relative to start of header (0x0000), relocated in RAM by func_000121b4(hdr, streamRom).
    // PtrTablesV2 header layout (48 bytes):
    //   +0x00: "N64 PtrTablesV2\0" (16 bytes)
    //   +0x10: flags = 0 (u32)
    //   +0x14..+0x1F: reserved 0 (12 bytes)
    //   +0x20: count = waveCount (u32)
    //   +0x24: basenote offset (u32)
    //   +0x28: detune offset (u32)
    //   +0x2C: waves offset (u32)
    QByteArray hdr(48, 0);
    hdr.replace(0, 15, "N64 PtrTablesV2");
    put32(hdr, 0x10, 0U);
    put32(hdr, 0x20, quint32(waveCount));

    const quint32 basenoteOff = quint32(hdr.size());
    for (int i = 0; i < waveCount; ++i)
        hdr.append(char(basenoteByte));
    padTo(hdr, 4, 0);

    const quint32 detuneOff = quint32(hdr.size());
    for (int i = 0; i < waveCount; ++i) {
        // func_0001390c reads *(u8 *)detune as signed cents, then writes float in-place.
        hdr.append(char(detuneByte));
        hdr.append(char(0));
        hdr.append(char(0));
        hdr.append(char(0));
    }

    const quint32 wavesTableOff = quint32(hdr.size());
    for (int i = 0; i < waveCount; ++i)
        appendU32Be(hdr, 0U); // patched below

    put32(hdr, 0x24, basenoteOff);
    put32(hdr, 0x28, detuneOff);
    put32(hdr, 0x2C, wavesTableOff);

    // Shared ALADPCMBook (order = 2, npred = 4, 64 s16 coefficients = 8 + 128 = 136 bytes).
    // 16-byte cache-line isolated so CPU pointer relocation never shares a D-cache line with RSP book data.
    padTo(hdr, 16, 0);
    const quint32 bookOff = quint32(hdr.size());
    appendU32Be(hdr, quint32(left.order));
    appendU32Be(hdr, quint32(left.predictorCount));
    for (qint16 coeff : left.codebook)
        appendU16Be(hdr, quint16(coeff));
    padTo(hdr, 16, 0);

    // ALADPCMLoop structs (44 bytes each) when looping.
    quint32 loopOff[2]{0, 0};
    if (loop) {
        for (int i = 0; i < waveCount; ++i) {
            const auto &enc = (i == 0) ? left : *right;
            padTo(hdr, 16, 0);
            loopOff[i] = quint32(hdr.size());
            appendU32Be(hdr, quint32(enc.loopStart));
            appendU32Be(hdr, quint32(enc.loopEnd));
            appendU32Be(hdr, 0xFFFFFFFFU); // infinite hardware loop
            for (qint16 st : enc.loopState)
                appendU16Be(hdr, quint16(st));
        }
        padTo(hdr, 16, 0);
    }

    // Stream frame buffer: L frames followed by R frames (16-byte aligned).
    QByteArray stream = left.frames;
    quint32 rightStreamOff = 0;
    if (stereo) {
        padTo(stream, 16, 0);
        rightStreamOff = quint32(stream.size());
        stream.append(right->frames);
    }
    padTo(stream, 16, 0);

    // ALWaveTable structs (24 bytes each).
    for (int i = 0; i < waveCount; ++i) {
        const auto &enc = (i == 0) ? left : *right;
        padTo(hdr, 4, 0);
        const quint32 wtOff = quint32(hdr.size());
        put32(hdr, int(wavesTableOff) + i * 4, wtOff);
        appendU32Be(hdr, i == 0 ? 0U : rightStreamOff); // base relative to stream_rom
        appendU32Be(hdr, quint32(enc.frames.size()));   // length (multiple of 9)
        hdr.append(char(0));                            // AL_ADPCM_WAVE
        hdr.append(char(0));                            // flags = 0 (unrelocated)
        hdr.append(char(0));
        hdr.append(char(0));
        appendU32Be(hdr, loopOff[i]);
        appendU32Be(hdr, bookOff);
        appendU32Be(hdr, 0U);
    }

    // Trigger song placed right after PtrTablesV2 (16-byte aligned).
    padTo(hdr, 16, 0);
    const quint16 songRel = quint16(hdr.size());
    hdr.append(buildStreamTriggerSong(stereo, loop, durationMs));
    padTo(hdr, 16, 0);

    if (hdr.size() > 4096)
        throw Error("Internal error: LCBGM1 header exceeds expected size");

    // Pack LCBGM001 container (32-byte header + hdr + stream).
    QByteArray container(kStreamHeaderBytes, 0);
    std::memcpy(container.data(), kStreamMagic, 8);
    put32(container, 8, (stereo ? 1U : 0U) | (loop ? 2U : 0U));
    put32(container, 12, quint32(sampleRate));
    put32(container, 16, quint32(hdr.size()));
    put32(container, 20, quint32(stream.size()));
    put16(container, 24, songRel);
    put16(container, 26, 0U);
    put32(container, 28, quint32(std::max(0, durationMs)));
    container.append(hdr);
    container.append(stream);
    return container;
}

UnpackedLcBgmStream CustomMusicLibrary::unpackStream(const QByteArray &payload) {
    if (payload.size() < kStreamHeaderBytes ||
        payload.mid(0, 8) != QByteArray(kStreamMagic, 8))
        throw Error("Invalid LCBGM001 streaming audio payload");
    const quint32 flags = u32(payload, 8);
    const int rate = int(u32(payload, 12));
    const quint32 hdrSize = u32(payload, 16);
    const quint32 streamSize = u32(payload, 20);
    const quint16 songRel = u16(payload, 24);
    const int durMs = int(u32(payload, 28));
    if (hdrSize < 64 || hdrSize > 4096 || streamSize == 0 || songRel >= hdrSize ||
        qsizetype(kStreamHeaderBytes) + qsizetype(hdrSize) + qsizetype(streamSize) != payload.size())
        throw Error("Damaged LCBGM001 streaming audio dimensions");

    UnpackedLcBgmStream out;
    out.stereo = (flags & 1U) != 0;
    out.loop = (flags & 2U) != 0;
    out.sampleRate = rate;
    out.songRelOffset = songRel;
    out.durationMs = durMs;
    out.headerAndSong = payload.mid(kStreamHeaderBytes, qsizetype(hdrSize));
    out.streamFrames = payload.mid(kStreamHeaderBytes + qsizetype(hdrSize), qsizetype(streamSize));
    return out;
}

CustomTrackEntry CustomMusicLibrary::importWav(int slot, const QString &name,
                                               const QByteArray &wavBytes, int targetSampleRate,
                                               bool stereo, bool loop, int loopStartMs,
                                               int loopEndMs, int volume) {
    if (slot < 0 || slot >= maxSlots)
        throw Error("Custom music track slot must be between 0 and 127");
    const auto decoded = loadWavForN64(wavBytes, targetSampleRate, stereo);
    const int effLoopStartMs = (loopStartMs > 0) ? loopStartMs
                                                 : (decoded.hasSmplLoop ? decoded.smplLoopStartMs : 0);
    const int effLoopEndMs = (loopEndMs > effLoopStartMs)
                                 ? loopEndMs
                                 : (decoded.hasSmplLoop ? decoded.smplLoopEndMs : decoded.durationMs);
    const int startSample = int((qint64(effLoopStartMs) * targetSampleRate) / 1000LL);
    const int endSample = int((qint64(effLoopEndMs) * targetSampleRate) / 1000LL);

    const auto encL = encodeVadpcmMono(decoded.left, loop, startSample, endSample);
    std::optional<VadpcmEncoded> encR;
    if (stereo)
        encR = encodeVadpcmMono(decoded.right, loop, startSample, endSample);

    CustomTrackEntry entry;
    entry.slot = slot;
    entry.name = name.trimmed().isEmpty() ? QString("Custom Track %1").arg(slot) : name.trimmed();
    entry.kind = CustomTrackKind::VadpcmStream;
    entry.volume = std::clamp(volume, 0, 150);
    entry.sampleRate = targetSampleRate;
    entry.stereo = stereo;
    entry.loop = loop;
    entry.loopStartMs = effLoopStartMs;
    entry.loopEndMs = effLoopEndMs;
    entry.durationMs = decoded.durationMs;
    entry.payload = packStream(encL, encR ? &*encR : nullptr, targetSampleRate, loop, decoded.durationMs);
    return entry;
}

CustomTrackEntry CustomMusicLibrary::importCompiledMidi(int slot, const QString &name,
                                                        const QByteArray &libmusSong,
                                                        int durationMs, bool loop, int volume,
                                                        const QByteArray &midiSource,
                                                        const QJsonObject &midiTweaks) {
    if (slot < 0 || slot >= maxSlots)
        throw Error("Custom music track slot must be between 0 and 127");
    if (libmusSong.size() < 48 || u32(libmusSong, 0) != 0x00000215U || libmusSong.size() > 40960)
        throw Error("Invalid compiled libmus v2.15 song binary");
    CustomTrackEntry entry;
    entry.slot = slot;
    entry.name = name.trimmed().isEmpty() ? QString("Custom MIDI %1").arg(slot) : name.trimmed();
    entry.kind = CustomTrackKind::LibmusMidi;
    entry.volume = std::clamp(volume, 0, 150);
    entry.sampleRate = 32000;
    entry.stereo = true;
    entry.loop = loop;
    entry.durationMs = std::max(0, durationMs);
    entry.payload = libmusSong;
    entry.midiSource = midiSource;
    entry.midiTweaks = midiTweaks;
    return entry;
}

CustomMusicLibrary CustomMusicLibrary::load(const Rom &rom) {
    CustomMusicLibrary lib;
    if (rom.revision() != 0)
        return lib;
    const auto manifest = ShiftableManifest::read(rom);
    if (!manifest || manifest->customMusic.isEmpty())
        return lib;
    const auto tracksObj = manifest->customMusic["tracks"].toObject();
    const auto &bytes = rom.bytes();
    for (auto it = tracksObj.begin(); it != tracksObj.end(); ++it) {
        bool ok = false;
        const int slot = it.key().toInt(&ok);
        if (!ok || slot < 0 || slot >= maxSlots || !it.value().isObject())
            throw Error("Invalid custom music manifest entry");
        const auto m = it.value().toObject();
        CustomTrackEntry e;
        e.slot = slot;
        e.name = m["name"].toString();
        const QString kind = m["kind"].toString();
        e.kind = (kind == "libmusMidi") ? CustomTrackKind::LibmusMidi : CustomTrackKind::VadpcmStream;
        e.volume = std::clamp(m["volume"].toInt(100), 0, 150);
        e.sampleRate = m["sampleRate"].toInt(22050);
        e.stereo = m["stereo"].toBool(true);
        e.loop = m["loop"].toBool(true);
        e.loopStartMs = m["loopStartMs"].toInt(0);
        e.loopEndMs = m["loopEndMs"].toInt(0);
        e.durationMs = m["durationMs"].toInt(0);

        const quint32 hdrRom = quint32(m["headerRom"].toInteger());
        const quint32 hdrSize = quint32(m["headerSize"].toInteger());
        if (hdrRom < 0x2800000U || quint64(hdrRom) + hdrSize > quint64(bytes.size()))
            throw Error(QString("Custom music track %1 header is outside cartridge bounds").arg(slot));
        if (e.kind == CustomTrackKind::LibmusMidi) {
            e.payload = bytes.mid(qsizetype(hdrRom), qsizetype(hdrSize));
        } else {
            const quint32 streamRom = quint32(m["streamRom"].toInteger());
            const quint32 streamSize = quint32(m["streamSize"].toInteger());
            const quint16 songRel = quint16(m["songRel"].toInt());
            if (streamRom < 0x2800000U || quint64(streamRom) + streamSize > quint64(bytes.size()))
                throw Error(QString("Custom music track %1 stream is outside cartridge bounds").arg(slot));
            QByteArray container(kStreamHeaderBytes, 0);
            std::memcpy(container.data(), kStreamMagic, 8);
            put32(container, 8, (e.stereo ? 1U : 0U) | (e.loop ? 2U : 0U));
            put32(container, 12, quint32(e.sampleRate));
            put32(container, 16, hdrSize);
            put32(container, 20, streamSize);
            put16(container, 24, songRel);
            put16(container, 26, 0U);
            put32(container, 28, quint32(std::max(0, e.durationMs)));
            container.append(bytes.mid(qsizetype(hdrRom), qsizetype(hdrSize)));
            container.append(bytes.mid(qsizetype(streamRom), qsizetype(streamSize)));
            e.payload = std::move(container);
        }
        lib.tracks_.insert(slot, e);
    }
    lib.loaded_ = lib.tracks_;
    return lib;
}

const CustomTrackEntry *CustomMusicLibrary::track(int slot) const {
    const auto it = tracks_.constFind(slot);
    return it == tracks_.cend() ? nullptr : &it.value();
}

int CustomMusicLibrary::nextAvailableSlot() const {
    for (int s = firstAddedSlot; s < maxSlots; ++s)
        if (!tracks_.contains(s))
            return s;
    return -1;
}

void CustomMusicLibrary::setTrack(const CustomTrackEntry &entry) {
    if (entry.slot < 0 || entry.slot >= maxSlots)
        throw Error("Custom music track slot must be between 0 and 127");
    tracks_.insert(entry.slot, entry);
}

void CustomMusicLibrary::removeTrack(int slot) {
    tracks_.remove(slot);
}

quint64 CustomMusicLibrary::totalPayloadBytes() const {
    quint64 total = 0;
    for (const auto &e : tracks_)
        total += quint64(e.payload.size());
    return total;
}

QJsonObject CustomMusicLibrary::json() const {
    QJsonObject tracksObj;
    for (auto it = tracks_.cbegin(); it != tracks_.cend(); ++it)
        tracksObj[QString::number(it.key())] = it.value().json();
    return {{"version", 1}, {"tracks", tracksObj}};
}

QJsonObject CustomMusicLibrary::romComparableJson() const {
    QJsonObject tracksObj;
    for (auto it = tracks_.cbegin(); it != tracks_.cend(); ++it)
        tracksObj[QString::number(it.key())] = it.value().romComparableJson();
    return {{"version", 1}, {"tracks", tracksObj}};
}

void CustomMusicLibrary::apply(const QJsonObject &obj) {
    if (obj.isEmpty()) {
        tracks_.clear();
        return;
    }
    if (obj["version"].toInt() != 1 || !obj["tracks"].isObject())
        throw Error("Invalid customMusic project section");
    QMap<int, CustomTrackEntry> next;
    const auto tracksObj = obj["tracks"].toObject();
    for (auto it = tracksObj.begin(); it != tracksObj.end(); ++it) {
        bool ok = false;
        const int slot = it.key().toInt(&ok);
        if (!ok || !it.value().isObject())
            throw Error("Invalid custom music slot key: " + it.key());
        next.insert(slot, CustomTrackEntry::fromJson(slot, it.value().toObject()));
    }
    tracks_ = std::move(next);
}

CustomMusicRomLayout CustomMusicLibrary::appendToRom(QByteArray &image) const {
    CustomMusicRomLayout out;
    if (tracks_.isEmpty())
        return out;

    while (image.size() < 0x2800000)
        image.append(char(-1));
    padTo(image, 16, char(-1));
    out.totalSpanStart = quint32(image.size());

    // Reserve 128 * 16 = 2048 bytes for LcBgmEntry[128] directory at start of span.
    out.tableRomOffset = out.totalSpanStart;
    QByteArray table(maxSlots * 16, 0);
    image.append(table);

    QJsonObject metaTracks;
    for (auto it = tracks_.cbegin(); it != tracks_.cend(); ++it) {
        const auto &e = it.value();
        padTo(image, 16, char(-1));
        quint32 hdrRom = 0;
        quint32 hdrSize = 0;
        quint32 streamRom = 0;
        quint32 streamSize = 0;
        quint16 songRel = 0;

        if (e.kind == CustomTrackKind::VadpcmStream) {
            const auto unpacked = unpackStream(e.payload);
            hdrRom = quint32(image.size());
            hdrSize = quint32(unpacked.headerAndSong.size());
            image.append(unpacked.headerAndSong);
            padTo(image, 16, char(-1));
            streamRom = quint32(image.size());
            streamSize = quint32(unpacked.streamFrames.size());
            image.append(unpacked.streamFrames);
            songRel = unpacked.songRelOffset;
        } else {
            QByteArray songBytes = e.payload;
            padTo(songBytes, 16, 0);
            hdrRom = quint32(image.size());
            hdrSize = quint32(songBytes.size());
            image.append(songBytes);
        }

        if (quint64(image.size()) > romCeilingBytes) {
            throw Error(QString("Custom music tracks exceed the 64 MiB N64 cartridge ceiling (%1 MiB used). "
                                "Use 22050 Hz / 16000 Hz or mono streaming, or convert tracks to MIDI.")
                            .arg(double(image.size()) / (1024.0 * 1024.0), 0, 'f', 1));
        }

        // LcBgmEntry (16 bytes, big-endian):
        //   +00: header_rom (u32)
        //   +04: header_size (u32)
        //   +08: stream_rom (u32, 0 = normal libmus MIDI using retail bgmBank)
        //   +0C: volume (u16, 0..32767)
        //   +0E: song_rel (u16, offset of MusSong inside header)
        const quint16 scaledVol = quint16(std::clamp(int(std::llround(double(e.volume) * 266.24)), 0, 32767));
        const int off = e.slot * 16;
        put32(table, off + 0, hdrRom);
        put32(table, off + 4, hdrSize);
        put32(table, off + 8, streamRom);
        put16(table, off + 12, scaledVol);
        put16(table, off + 14, songRel);

        metaTracks[QString::number(e.slot)] = QJsonObject{
            {"name", e.name},
            {"kind", e.kind == CustomTrackKind::VadpcmStream ? "vadpcmStream" : "libmusMidi"},
            {"volume", e.volume},
            {"sampleRate", e.sampleRate},
            {"stereo", e.stereo},
            {"loop", e.loop},
            {"loopStartMs", e.loopStartMs},
            {"loopEndMs", e.loopEndMs},
            {"durationMs", e.durationMs},
            {"headerRom", qint64(hdrRom)},
            {"headerSize", qint64(hdrSize)},
            {"streamRom", qint64(streamRom)},
            {"streamSize", qint64(streamSize)},
            {"songRel", int(songRel)}};
    }

    padTo(image, 16, char(-1));
    image.replace(qsizetype(out.tableRomOffset), table.size(), table);
    out.totalSpanBytes = quint32(image.size()) - out.totalSpanStart;
    out.manifestMeta = QJsonObject{{"version", 1}, {"tracks", metaTracks}};
    return out;
}

} // namespace lordly
