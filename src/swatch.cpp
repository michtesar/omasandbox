#include "swatch.h"

#include "assets.h"
#include "world.h"

QImage Swatch::requestImage(const QString &id, QSize *size, const QSize &requested) {
    const QSize at(std::clamp(requested.width(), 4, 200), std::clamp(requested.height(), 4, 60));
    QImage image(at, QImage::Format_RGB32);
    const ElementTable &table = Assets::elements();
    const Element &e = table[table.find(id.toStdString())];
    Rng rng;
    rng.state = 12345;
    for (int y = 0; y < at.height(); ++y)
        for (int x = 0; x < at.width(); ++x) {
            uint8_t shade = World::shade(e, x, y, rng);
            if (e.pattern == Pattern::Age) // flames: hot at the bottom
                shade = uint8_t(std::clamp(y * 255 / at.height() + int(shade) / 3 - 40, 0, 255));
            const float light = 1 + (float(shade * 37 & 63) / 63 - 0.5f) * 0.10f + (y == 0 ? 0.16f : y == at.height() - 1 ? -0.16f : 0.0f);
            const uint32_t c = e.colors[size_t(shade) * e.colors.size() >> 8];
            const auto channel = [&](int shift) { return int(std::clamp(float(c >> shift & 255) * light, 0.0f, 255.0f)); };
            image.setPixel(x, y, qRgb(channel(16), channel(8), channel(0)));
        }
    if (size)
        *size = at;
    return image;
}
