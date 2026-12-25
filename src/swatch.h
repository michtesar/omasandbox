#pragma once

#include <QQuickImageProvider>

// A patch of an element for its button, image://element/<key>, a pixel a cell.
class Swatch : public QQuickImageProvider {
public:
    Swatch() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requested) override;
};
