#pragma once

#include <QImage>
#include <QString>

#include "world.h"

// A saved world is a PNG of itself with the world tucked into a text chunk, so
// a folder of saves is a folder of pictures, and sending someone the picture
// sends them the world.
namespace SaveFile {

bool write(const World &world, const QImage &picture, const QString &path, QString *error);
// Replaces what is in `world`. Elements are stored by name, so a save outlives
// changes to the table; what no longer exists comes back as nothing.
bool read(World &world, const QString &path, QString *error);

QByteArray pack(const World &world);
bool unpack(World &world, const QByteArray &data);

} // namespace SaveFile
