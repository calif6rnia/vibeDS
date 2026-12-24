#include "ReplayFile.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QSaveFile>
#include <QtEndian>
namespace duo {
ReplayFlags ReplayFlags::from(const Settings& s) {
    ReplayFlags f; f.jit = s.emu_jit; f.wideCull = s.emu_wide_cull; f.profileEnabled = s.profile_enabled; f.aspect = s.disp_aspect; f.sndInterp = s.snd_interp; return f;
}
void ReplayFlags::applyTo(Settings& s) const {
    s.emu_jit = jit; s.emu_wide_cull = wideCull; s.profile_enabled = profileEnabled; s.disp_aspect = aspect; s.snd_interp = sndInterp;
}
namespace {
constexpr char kMagic[8] = {'D','U','O','C','L','I','P','\x1A'};
constexpr quint32 kVersion = 2, kNoMicVersion = 1;      // 2: has a MICS chunk; clips without microphone input stay readable by older versions
constexpr qint64 kMaxChunk = 1024ll * 1024 * 1024, kMaxRaw = 512ll * 1024 * 1024;
constexpr int kMaxFrames = 60 * 60 * 60 * 24;           // 24 hours

QByteArray zip(const void* p, size_t n) { return qCompress(static_cast<const uchar*>(p), qsizetype(n), 6); }
bool unzip(const QByteArray& in, QByteArray& out, qint64 maxRaw = kMaxRaw) {
    if (in.size() < 4) return false;
    if (qint64(qFromBigEndian<quint32>(in.constData())) > maxRaw) return false;       // size field written by qCompress
    if (qFromBigEndian<quint32>(in.constData()) == 0) { out = QByteArray(""); return true; }   // nothing stored: no save memory, or a clip too short for a state check
    out = qUncompress(in);
    return !out.isNull() && out.size() == qint64(qFromBigEndian<quint32>(in.constData()));
}
bool writeChunk(QIODevice& f, const char* id, const QByteArray& d) {
    char h[16]; memcpy(h, id, 4); qToLittleEndian<quint64>(quint64(d.size()), h + 4); qToLittleEndian<quint32>(ReplayFile::crc32(d.constData(), size_t(d.size())), h + 12);
    return f.write(h, 16) == 16 && f.write(d) == d.size();
}
QJsonObject camJson(const CameraKey& k) {
    return {{"frame", k.frame}, {"zoom", k.cam.zoom}, {"perspective", k.cam.perspective}, {"yaw", k.cam.yaw}, {"pitch", k.cam.pitch}, {"roll", k.cam.roll},
            {"panX", k.cam.panX}, {"panY", k.cam.panY}, {"dolly", k.cam.dolly}, {"pivotDistance", k.cam.pivotDistance}};
}
float num(const QJsonObject& o, const char* k, double def) { double v = o[QLatin1String(k)].toDouble(def); return float(std::isfinite(v) ? std::clamp(v, -1e6, 1e6) : def); }
CameraKey camFrom(const QJsonObject& o) {
    CameraKey k; k.frame = std::max(0, o["frame"].toInt());
    k.cam.zoom = std::clamp(num(o, "zoom", 1), 0.05f, 20.f); k.cam.perspective = std::clamp(num(o, "perspective", 0), 0.f, 1.f);
    k.cam.yaw = num(o, "yaw", 0); k.cam.pitch = num(o, "pitch", 0); k.cam.roll = num(o, "roll", 0);
    k.cam.panX = num(o, "panX", 0); k.cam.panY = num(o, "panY", 0); k.cam.dolly = num(o, "dolly", 0); k.cam.pivotDistance = num(o, "pivotDistance", 0);
    return k;
}
QByteArray header(const ReplayClip& c) {
    QJsonArray ar; for (auto& p : c.flags.patches) ar.append(QJsonArray{double(p[0]), double(p[1])});
    QJsonObject flags{{"jit", c.flags.jit}, {"wideCull", c.flags.wideCull}, {"profile", c.flags.profileEnabled}, {"aspect", c.flags.aspect}, {"sndInterp", c.flags.sndInterp}, {"patches", ar}};
    QJsonObject o{{"format", "duoclip"}, {"name", c.name}, {"gameCode", c.gameCode}, {"gameTitle", c.gameTitle}, {"romPath", c.romPath}, {"romSha1", c.romSha1}, {"romCrc32", double(c.romCrc)},
                  {"core", c.coreVersion}, {"date", c.date}, {"rtcStart", c.rtcStart}, {"frameCount", c.frameCount}, {"fps", c.fps}, {"hashInterval", ReplayClip::kHashInterval},
                  {"bottomIsMain", c.bottomIsMain}, {"flags", flags}};
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}
QByteArray cameraJson(const ReplayClip& c) { QJsonArray a; for (auto& k : c.camera) a.append(camJson(k)); return QJsonDocument(a).toJson(QJsonDocument::Compact); }
bool parseHeader(const QByteArray& d, ReplayClip& c) {
    auto doc = QJsonDocument::fromJson(d); if (!doc.isObject()) return false; auto o = doc.object();
    if (o["format"].toString() != "duoclip" || o["hashInterval"].toInt() != ReplayClip::kHashInterval) return false;
    c.name = o["name"].toString(); c.gameCode = o["gameCode"].toString(); c.gameTitle = o["gameTitle"].toString(); c.romPath = o["romPath"].toString(); c.romSha1 = o["romSha1"].toString();
    c.romCrc = quint32(o["romCrc32"].toDouble()); c.coreVersion = o["core"].toString(); c.date = o["date"].toString(); c.rtcStart = o["rtcStart"].toString();
    c.frameCount = o["frameCount"].toInt(-1); c.fps = o["fps"].toDouble(); c.bottomIsMain = o["bottomIsMain"].toBool(true);
    auto f = o["flags"].toObject(); c.flags.jit = f["jit"].toBool(true); c.flags.wideCull = f["wideCull"].toBool(true); c.flags.profileEnabled = f["profile"].toBool(true);
    c.flags.aspect = f["aspect"].toInt(1); c.flags.sndInterp = f["sndInterp"].toInt(2); c.flags.patches.clear();
    for (auto v : f["patches"].toArray()) { auto a = v.toArray(); if (a.size() == 2) c.flags.patches.push_back({quint32(a[0].toDouble()), quint32(a[1].toDouble())}); }
    return c.frameCount > 0 && c.frameCount <= kMaxFrames && c.fps > 10 && c.fps < 240;
}
bool fail(QString* e, const QString& t) { if (e) *e = t; return false; }

// Microphone, per run of frames: varint frames, then kind 0 silence, 1 blow (one u32 seed per frame), 2 samples (varint count + s16 differences per frame, low bytes then high bytes)
void putVar(QByteArray& b, quint32 v); bool getVar(const uchar*& p, const uchar* e, quint32& v);
bool hasMic(const std::vector<InputFrame>& in) { for (auto& f : in) if (f.blow || (f.mic && !f.mic->empty())) return true; return false; }
QByteArray packMic(const std::vector<InputFrame>& in) {
    QByteArray b; auto kind = [](const InputFrame& f) { return (f.blow ? 1 : 0) | (f.mic && !f.mic->empty() ? 2 : 0); };
    for (size_t i = 0; i < in.size();) {
        const int k = kind(in[i]); size_t j = i + 1; while (j < in.size() && kind(in[j]) == k) j++;
        putVar(b, quint32(j - i)); b.append(char(k));
        for (; i < j; i++) {
            if (k & 1) { char s[4]; qToLittleEndian<quint32>(in[i].blow, s); b.append(s, 4); }
            if (k & 2) { const auto& v = *in[i].mic; putVar(b, quint32(v.size())); QByteArray lo, hi; int16_t last = 0; for (int16_t x : v) { const quint16 d = quint16(x - last); last = x; lo.append(char(d & 255)); hi.append(char(d >> 8)); } b += lo; b += hi; }
        }
    }
    return zip(b.constData(), size_t(b.size()));
}
bool unpackMic(const QByteArray& data, std::vector<InputFrame>& in) {
    QByteArray raw; if (!unzip(data, raw)) return false;
    auto p = reinterpret_cast<const uchar*>(raw.constData()), e = p + raw.size(); size_t i = 0;
    while (p < e) {
        quint32 n; if (!getVar(p, e, n) || p >= e || n == 0 || n > in.size() - i) return false;
        const int k = *p++; if (k > 3) return false;
        for (const size_t j = i + n; i < j; i++) {
            if (k & 1) { if (e - p < 4) return false; in[i].blow = qFromLittleEndian<quint32>(p); p += 4; }
            if (k & 2) { quint32 c; if (!getVar(p, e, c) || c > 4096 || e - p < qint64(c) * 2) return false; auto v = std::make_shared<std::vector<int16_t>>(c); int16_t last = 0; for (quint32 s = 0; s < c; s++) { last = int16_t(last + int16_t(quint16(p[s]) | quint16(p[c + s]) << 8)); (*v)[s] = last; } p += size_t(c) * 2; in[i].mic = std::move(v); }
        }
    }
    return i == in.size();
}
bool loadImpl(const QString& path, ReplayClip& clip, QString* err, bool infoOnly) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return fail(err, "Cannot open the clip: " + f.errorString());
    char head[12];
    if (f.read(head, 12) != 12 || memcmp(head, kMagic, 8) != 0) return fail(err, "This is not a Duolume clip.");
    quint32 ver = qFromLittleEndian<quint32>(head + 8);
    if (ver == 0 || ver > kVersion) return fail(err, QString("This clip was made by a newer version of Duolume (format %1).").arg(ver));
    ReplayClip c; bool gotHead = false, gotState = false, gotInputs = false, gotEnd = false, gotMics = false; QByteArray inputs, mics;
    while (!f.atEnd()) {
        char h[16];
        if (f.read(h, 16) != 16) return fail(err, "The clip is truncated.");
        quint64 size = qFromLittleEndian<quint64>(h + 4); quint32 crc = qFromLittleEndian<quint32>(h + 12); QByteArray id(h, 4);
        if (size > quint64(kMaxChunk) || qint64(size) > f.size() - f.pos()) return fail(err, "The clip is truncated or damaged (" + id.trimmed().toPercentEncoding() + ").");
        bool meta = id == "HEAD" || id == "CAMK" || id == "THMB";
        if (infoOnly && !meta) { if (gotHead && id != "END ") { gotEnd = true; break; } f.seek(f.pos() + qint64(size)); continue; }
        QByteArray d = f.read(qint64(size));
        if (d.size() != qint64(size) || ReplayFile::crc32(d.constData(), size_t(d.size())) != crc) return fail(err, "The clip is damaged (checksum mismatch in " + id.trimmed().toPercentEncoding() + ").");
        QByteArray raw;
        if (id == "HEAD") { if (!parseHeader(d, c)) return fail(err, "The clip header is invalid."); gotHead = true; }
        else if (id == "CAMK") { for (auto v : QJsonDocument::fromJson(d).array()) c.camera.push_back(camFrom(v.toObject())); std::sort(c.camera.begin(), c.camera.end(), [](auto& a, auto& b) { return a.frame < b.frame; }); }
        else if (id == "THMB") c.thumbnail = d;
        else if (id == "STAT") { if (!unzip(d, raw)) return fail(err, "The starting state is damaged."); c.state.assign(raw.begin(), raw.end()); gotState = !c.state.empty(); }
        else if (id == "SAVE") { if (!unzip(d, raw)) return fail(err, "The save memory is damaged."); c.save.assign(raw.begin(), raw.end()); }
        else if (id == "INPT") { inputs = d; gotInputs = true; }
        else if (id == "MICS") { mics = d; gotMics = true; }
        else if (id == "HASH") { if (!unzip(d, raw) || raw.size() % 8) return fail(err, "The state checks are damaged."); c.hashes.resize(size_t(raw.size() / 8)); for (size_t i = 0; i < c.hashes.size(); i++) c.hashes[i] = qFromLittleEndian<quint64>(raw.constData() + i * 8); }
        else if (id == "END ") { gotEnd = true; break; }
    }
    if (!gotHead) return fail(err, "The clip has no header.");
    if (!infoOnly) {
        if (!gotState || !gotInputs || !gotEnd) return fail(err, "The clip is truncated.");
        if (!ReplayFile::unpackInputs(inputs, c.frameCount, c.inputs)) return fail(err, "The recorded inputs are damaged.");
        if (ver >= 2 && !gotMics) return fail(err, "The recorded microphone sound is missing.");
        if (gotMics && !unpackMic(mics, c.inputs)) return fail(err, "The recorded microphone sound is damaged.");
    }
    for (auto& k : c.camera) k.frame = std::min(k.frame, c.frameCount - 1);
    clip = std::move(c); return true;
}
void putVar(QByteArray& b, quint32 v) { while (v >= 128) { b.append(char(v | 128)); v >>= 7; } b.append(char(v)); }
bool getVar(const uchar*& p, const uchar* e, quint32& v) { v = 0; for (int s = 0; s < 35; s += 7) { if (p >= e) return false; uchar c = *p++; v |= quint32(c & 127) << s; if (!(c & 128)) return true; } return false; }
}
// Runs of identical input: varint length, then keys (u16), flags, x, y ; zlib on top.
QByteArray ReplayFile::packInputs(const std::vector<InputFrame>& in) {
    QByteArray b;
    for (size_t i = 0; i < in.size();) {
        const InputFrame& a = in[i]; size_t j = i + 1;
        while (j < in.size() && in[j].keys == a.keys && in[j].touching == a.touching && in[j].x == a.x && in[j].y == a.y && in[j].lid == a.lid) j++;
        putVar(b, quint32(j - i)); putVar(b, a.keys); b.append(char((a.touching ? 1 : 0) | (a.lid ? 2 : 0))); b.append(char(a.x)); b.append(char(a.y)); i = j;
    }
    return zip(b.constData(), size_t(b.size()));
}
bool ReplayFile::unpackInputs(const QByteArray& data, int frames, std::vector<InputFrame>& out) {
    QByteArray raw; if (frames <= 0 || frames > kMaxFrames || !unzip(data, raw)) return false;
    out.clear(); out.reserve(size_t(frames));
    auto p = reinterpret_cast<const uchar*>(raw.constData()), e = p + raw.size();
    while (p < e) {
        quint32 n; InputFrame a; if (!getVar(p, e, n) || !getVar(p, e, a.keys) || e - p < 3) return false;
        uchar fl = *p++; a.touching = fl & 1; a.lid = fl & 2; a.x = *p++; a.y = *p++;
        if (n == 0 || n > quint32(frames) - out.size()) return false;
        out.insert(out.end(), n, a);
    }
    return out.size() == size_t(frames);
}
bool ReplayFile::save(const QString& path, const ReplayClip& c, QString* err) {
    if (c.frameCount <= 0 || size_t(c.frameCount) != c.inputs.size() || c.state.empty()) return fail(err, "The recording is empty.");
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return fail(err, "Cannot write the clip: " + f.errorString());
    char ver[4]; const bool mic = hasMic(c.inputs); qToLittleEndian<quint32>(mic ? kVersion : kNoMicVersion, ver);
    QByteArray hashes(qsizetype(c.hashes.size() * 8), Qt::Uninitialized); for (size_t i = 0; i < c.hashes.size(); i++) qToLittleEndian<quint64>(c.hashes[i], hashes.data() + i * 8);
    bool ok = f.write(kMagic, 8) == 8 && f.write(ver, 4) == 4 && writeChunk(f, "HEAD", header(c)) && writeChunk(f, "CAMK", cameraJson(c)) && writeChunk(f, "THMB", c.thumbnail)
        && writeChunk(f, "STAT", zip(c.state.data(), c.state.size())) && writeChunk(f, "SAVE", zip(c.save.data(), c.save.size())) && writeChunk(f, "INPT", packInputs(c.inputs)) && (!mic || writeChunk(f, "MICS", packMic(c.inputs)))
        && writeChunk(f, "HASH", zip(hashes.constData(), size_t(hashes.size()))) && writeChunk(f, "END ", {});
    if (!ok) { f.cancelWriting(); return fail(err, "Cannot write the clip: " + f.errorString()); }
    if (!f.commit()) return fail(err, "Cannot write the clip: " + f.errorString());
    return true;
}
bool ReplayFile::load(const QString& path, ReplayClip& clip, QString* err) { return loadImpl(path, clip, err, false); }
bool ReplayFile::loadInfo(const QString& path, ReplayClip& clip, QString* err) { return loadImpl(path, clip, err, true); }
bool ReplayFile::updateMeta(const QString& path, const ReplayClip& meta, QString* err) {
    ReplayClip c; if (!load(path, c, err)) return false;
    c.name = meta.name; c.camera = meta.camera; if (!meta.thumbnail.isEmpty()) c.thumbnail = meta.thumbnail;
    return save(path, c, err);
}
quint32 ReplayFile::crc32(const void* data, size_t n, quint32 crc) {
    static const auto table = [] { std::array<quint32, 256> t{}; for (quint32 i = 0; i < 256; i++) { quint32 c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[i] = c; } return t; }();
    auto p = static_cast<const uchar*>(data); crc = ~crc; while (n--) crc = table[(crc ^ *p++) & 255] ^ (crc >> 8); return ~crc;
}
bool ReplayFile::romIdentity(const QString& path, quint32* crc, QString* sha1) {
    static QMutex m; static QHash<QString, QPair<quint32, QString>> cache;
    QFileInfo fi(path); if (!fi.isFile()) return false;
    QString key = fi.absoluteFilePath() + '|' + QString::number(fi.size()) + '|' + QString::number(fi.lastModified().toMSecsSinceEpoch());
    { QMutexLocker l(&m); auto it = cache.constFind(key); if (it != cache.constEnd()) { if (crc) *crc = it->first; if (sha1) *sha1 = it->second; return true; } }
    QFile f(path); if (!f.open(QIODevice::ReadOnly)) return false;
    QCryptographicHash h(QCryptographicHash::Sha1); quint32 c = 0;
    while (!f.atEnd()) { QByteArray b = f.read(4 << 20); if (b.isEmpty()) return false; h.addData(b); c = crc32(b.constData(), size_t(b.size()), c); }
    QString s = QString::fromLatin1(h.result().toHex());
    { QMutexLocker l(&m); cache.insert(key, {c, s}); }
    if (crc) *crc = c; if (sha1) *sha1 = s; return true;
}
}
