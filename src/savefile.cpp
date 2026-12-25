#include "savefile.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDataStream>
#include <QHash>
#include <QImageReader>
#include <QSaveFile>

#include <cmath>

namespace {

constexpr quint32 kMagic = 0x4f4d5342; // "OMSB"
constexpr int kLargest = 4096;
const QString kChunk = "omasandbox";

// These hold another element's id in `life`, which has to travel by name.
bool holdsElement(const Element &e) {
    return e.act == Act::Clone || e.act == Act::Filter || e.act == Act::Pipe;
}

} // namespace

QByteArray SaveFile::pack(const World &world) {
    QStringList names;
    QHash<Id, quint16> places;
    const auto place = [&](Id id) {
        const auto it = places.constFind(id);
        if (it != places.constEnd())
            return *it;
        const quint16 at = quint16(names.size());
        names << QString::fromStdString(world.table()[id].key);
        places.insert(id, at);
        return at;
    };
    QByteArray cells;
    QDataStream out(&cells, QIODevice::WriteOnly);
    out.setFloatingPointPrecision(QDataStream::SinglePrecision);
    for (const Cell &c : world.cells()) {
        out << place(c.id);
        if (!c.id)
            continue;
        const qint16 life = holdsElement(world.table()[c.id]) && c.life > 0 ? qint16(place(Id(c.life))) : c.life;
        out << c.shade << c.charge << c.temp << life << c.paint << qint8(c.vx) << qint8(c.vy) << c.flags;
    }
    QByteArray all;
    QDataStream header(&all, QIODevice::WriteOnly);
    header.setFloatingPointPrecision(QDataStream::SinglePrecision);
    header << kMagic << quint16(1) << quint16(world.width()) << quint16(world.height()) << world.airTemp
           << qint8(world.gravity) << quint8(world.edge) << names << cells;
    return qCompress(all, 6);
}

bool SaveFile::unpack(World &world, const QByteArray &data) {
    // qCompress puts the size first. A file can claim anything, so look at it
    // before believing it.
    if (data.size() < 8)
        return false;
    const quint32 size = quint32(quint8(data[0])) << 24 | quint32(quint8(data[1])) << 16 | quint32(quint8(data[2])) << 8 | quint8(data[3]);
    if (size > quint32(kLargest) * kLargest * 18 / 4)
        return false;
    const QByteArray all = qUncompress(data);
    QDataStream header(all);
    header.setFloatingPointPrecision(QDataStream::SinglePrecision);
    quint32 magic = 0;
    quint16 version = 0, width = 0, height = 0;
    float airTemp = 20;
    qint8 gravity = 1;
    quint8 edge = 0;
    QStringList names;
    QByteArray cells;
    header >> magic >> version >> width >> height >> airTemp >> gravity >> edge >> names >> cells;
    if (header.status() != QDataStream::Ok || magic != kMagic || version != 1 || width < 8 || height < 8
        || width > kLargest || height > kLargest || names.size() > kMaxElements || edge > 2 || !std::isfinite(airTemp))
        return false;

    QList<Id> ids;
    for (const QString &name : names)
        ids << world.table().find(name.toStdString());
    QDataStream in(cells);
    in.setFloatingPointPrecision(QDataStream::SinglePrecision);
    std::vector<Cell> grid(size_t(width) * height);
    for (Cell &c : grid) {
        quint16 at = 0;
        in >> at;
        c.temp = airTemp;
        const bool nothing = at < names.size() && names[at] == "empty";
        if (nothing)
            continue;
        qint8 vx = 0, vy = 0;
        in >> c.shade >> c.charge >> c.temp >> c.life >> c.paint >> vx >> vy >> c.flags;
        c.vx = vx;
        c.vy = vy;
        c.id = ids.value(at, kEmpty);
        if (!std::isfinite(c.temp))
            c.temp = airTemp;
        if (!c.id)
            c = Cell();
        else if (holdsElement(world.table()[c.id]))
            c.life = c.life > 0 ? qint16(ids.value(c.life, kEmpty)) : qint16(0);
    }
    if (in.status() != QDataStream::Ok)
        return false;
    world.airTemp = airTemp;
    world.gravity = std::clamp<int>(gravity, -1, 1);
    world.edge = Edge(edge);
    world.setCells(width, height, std::move(grid));
    return true;
}

bool SaveFile::write(const World &world, const QImage &picture, const QString &path, QString *error) {
    QImage image = picture;
    image.setText(kChunk, QString::fromLatin1(pack(world).toBase64()));
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

bool SaveFile::read(World &world, const QString &path, QString *error) {
    QImageReader reader(path, "png");
    const QString text = reader.text(kChunk);
    if (text.isEmpty() || !unpack(world, QByteArray::fromBase64(text.toLatin1()))) {
        if (error)
            *error = reader.canRead() ? QCoreApplication::translate("SaveFile", "There is no world inside this picture.")
                                      : reader.errorString();
        return false;
    }
    return true;
}
