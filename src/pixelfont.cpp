#include "pixelfont.h"

#include <QMap>
#include <QStringList>

#include <algorithm>

PixelFont::PixelFont(const QString &drawings) {
    char32_t nextIcon = 0xE000;
    const QStringList lines = drawings.split('\n');
    for (qsizetype at = 0; at < lines.size(); ++at) {
        if (!lines[at].startsWith("> "))
            continue;
        const QStringList names = lines[at].mid(2).split(' ', Qt::SkipEmptyParts);
        QVector<Glyph> block(names.size());
        for (auto &glyph : block)
            glyph.rows.fill(0, kRows);
        const bool icons = names[0].startsWith(':') && names[0].size() > 1;
        for (int row = 0; row < kBody + kBottom && at + 1 < lines.size(); ++row) {
            const QStringList parts = lines[++at].split('|');
            for (qsizetype g = 0; g < std::min(parts.size(), names.size()); ++g) {
                block[g].width = int(parts[g].size());
                // Icons are nine tall and sit a row higher, centred on capitals.
                const int to = kTop + row - (icons ? 1 : 0);
                for (qsizetype x = 0; x < parts[g].size(); ++x)
                    if (parts[g][x] == '#')
                        block[g].rows[to] |= quint16(1 << x);
            }
        }
        for (qsizetype g = 0; g < names.size(); ++g) {
            char32_t code = names[g].toUcs4().value(0);
            if (icons) {
                code = nextIcon++;
                m_icons.insert(names[g].mid(1), code);
            }
            m_glyphs.insert(code, block[g]);
        }
    }
    Glyph space;
    space.width = 3;
    space.rows.fill(0, kRows);
    m_glyphs.insert(' ', space);
    m_glyphs.insert(0xA0, space);
    m_glyphs.insert(0x202F, space);
    addAccented();
}

// Every Latin letter Unicode splits into a plain letter and one mark.
void PixelFont::addAccented() {
    struct Mark {
        QVector<quint16> rows; // bottom row last; drawn above, or below when under
        int width;
        bool under = false;
    };
    static const QHash<char32_t, Mark> marks{
        {0x300, {{0b01, 0b10}, 2}},            // grave
        {0x301, {{0b10, 0b01}, 2}},            // acute
        {0x302, {{0b010, 0b101}, 3}},          // circumflex
        {0x303, {{0b1010, 0b0101}, 4}},        // tilde
        {0x304, {{0, 0b111}, 3}},              // macron
        {0x306, {{0b1001, 0b0110}, 4}},        // breve
        {0x307, {{0, 0b1}, 1}},                // dot
        {0x308, {{0, 0b101}, 3}},              // diaeresis
        {0x30A, {{0b010, 0b101, 0b010}, 3}},   // ring
        {0x30B, {{0b1010, 0b0101}, 4}},        // double acute
        {0x30C, {{0b101, 0b010}, 3}},          // caron
        {0x323, {{0, 0b1}, 1, true}},          // dot below
        {0x326, {{0b10, 0b01}, 2, true}},      // comma below
        {0x327, {{0b10, 0b11}, 2, true}},      // cedilla
        {0x328, {{0b01, 0b10}, 2, true}},      // ogonek
    };
    const auto add = [&](char32_t code) {
        const QString parts = QChar::decomposition(code);
        const auto points = parts.toUcs4();
        if (points.size() != 2 || m_glyphs.contains(code) || !marks.contains(points[1]))
            return;
        char32_t letter = points[0];
        const Mark &mark = marks[points[1]];
        if (!mark.under && letter == 'i') letter = 0x131;
        if (!mark.under && letter == 'j') letter = 0x237;
        if (!m_glyphs.contains(letter))
            return; // a letter with two marks, or not a Latin one
        Glyph glyph = m_glyphs[letter];
        const char32_t base = points[0];
        // A caron on a tall letter is written as an apostrophe after it.
        if (points[1] == 0x30C && (base == 'd' || base == 't' || base == 'l' || base == 'L')) {
            const int x = base == 't' ? glyph.width : base == 'L' ? 3 : glyph.width + 1;
            glyph.rows[kTop] |= quint16(1 << x);
            glyph.rows[kTop + 1] |= quint16(1 << x);
            glyph.width = std::max(glyph.width, x + 1);
            m_glyphs.insert(code, glyph);
            return;
        }
        int first = kRows, last = 0;
        for (int row = 0; row < kRows; ++row)
            if (glyph.rows[row]) {
                first = std::min(first, row);
                last = row;
            }
        if (mark.width > glyph.width) { // a narrow i gets room for its mark
            const int shift = (mark.width - glyph.width) / 2;
            for (auto &row : glyph.rows)
                row = quint16(row << shift);
            glyph.width = mark.width;
        }
        const int x = mark.under && points[1] == 0x328 ? glyph.width - mark.width : (glyph.width - mark.width + 1) / 2;
        const int height = int(mark.rows.size());
        int top = mark.under ? std::max(last + 1, kTop + kBody) : first - height - 1;
        top = std::clamp(top, 0, kRows - height);
        for (int row = 0; row < height; ++row)
            glyph.rows[top + row] |= quint16(mark.rows[row] << x);
        m_glyphs.insert(code, glyph);
    };
    for (char32_t code = 0xC0; code < 0x250; ++code)
        add(code);
    for (char32_t code = 0x1E00; code < 0x1F00; ++code)
        add(code);
}

std::vector<std::string> PixelFont::write(const QString &text) const {
    std::vector<std::string> rows(static_cast<size_t>(kRows));
    for (const char32_t code : text.toUcs4()) {
        const Glyph glyph = m_glyphs.value(code, m_glyphs.value('?'));
        for (int row = 0; row < kRows; ++row) {
            for (int x = 0; x < glyph.width; ++x)
                rows[size_t(row)] += glyph.rows[row] >> x & 1 ? '#' : ' ';
            rows[size_t(row)] += ' ';
        }
    }
    // Without the empty rows round it, so it can be placed exactly.
    const auto blank = [](const std::string &row) { return row.find('#') == std::string::npos; };
    while (!rows.empty() && blank(rows.front()))
        rows.erase(rows.begin());
    while (!rows.empty() && blank(rows.back()))
        rows.pop_back();
    for (auto &row : rows)
        if (!row.empty())
            row.pop_back();
    return rows;
}

namespace {

// Big-endian, as everything in a TrueType file is.
struct Writer {
    QByteArray data;
    Writer &u8(int v) { data.append(char(v)); return *this; }
    Writer &u16(int v) { return u8(v >> 8 & 255).u8(v & 255); }
    Writer &u32(quint32 v) { return u16(int(v >> 16)).u16(int(v & 0xffff)); }
};

quint32 checksum(QByteArray data) {
    while (data.size() % 4)
        data.append('\0');
    quint32 sum = 0;
    for (qsizetype i = 0; i < data.size(); i += 4)
        sum += quint32(quint8(data[i])) << 24 | quint32(quint8(data[i + 1])) << 16 | quint32(quint8(data[i + 2])) << 8
            | quint32(quint8(data[i + 3]));
    return sum;
}

} // namespace

QByteArray PixelFont::trueType(const QString &family) const {
    constexpr int unit = 100, em = kRows * unit;
    constexpr int ascent = (kTop + kBody) * unit, descent = kBottom * unit;

    // Glyph 0 is what a missing character shows as; the rest go by code point.
    QMap<char32_t, int> order;
    QVector<Glyph> list{m_glyphs.value('?')};
    QList<char32_t> codes = m_glyphs.keys();
    std::sort(codes.begin(), codes.end());
    for (const char32_t code : codes)
        if (code < 0xFFFF) {
            order.insert(code, int(list.size()));
            list.append(m_glyphs[code]);
        }

    Writer glyf, loca, hmtx;
    int maxPoints = 0, maxContours = 0, widest = 0;
    for (const Glyph &glyph : list) {
        loca.u32(quint32(glyf.data.size()));
        hmtx.u16((glyph.width + 1) * unit).u16(0);
        widest = std::max(widest, (glyph.width + 1) * unit);
        // Each run of pixels in a row is a rectangle.
        struct Box { int x0, y0, x1, y1; };
        QVector<Box> boxes;
        for (int row = 0; row < kRows; ++row)
            for (int x = 0; x < glyph.width; ++x) {
                if (!(glyph.rows[row] >> x & 1))
                    continue;
                const int start = x;
                while (x + 1 < glyph.width && glyph.rows[row] >> (x + 1) & 1)
                    ++x;
                const int top = (kTop + kBody - row) * unit;
                boxes.append({start * unit, top - unit, (x + 1) * unit, top});
            }
        if (boxes.isEmpty())
            continue;
        int x0 = em * 4, y0 = em * 4, x1 = -em, y1 = -em;
        for (const Box &box : boxes) {
            x0 = std::min(x0, box.x0); y0 = std::min(y0, box.y0);
            x1 = std::max(x1, box.x1); y1 = std::max(y1, box.y1);
        }
        const int points = int(boxes.size()) * 4;
        maxPoints = std::max(maxPoints, points);
        maxContours = std::max(maxContours, int(boxes.size()));
        glyf.u16(int(boxes.size())).u16(x0).u16(y0).u16(x1).u16(y1);
        for (int i = 0; i < boxes.size(); ++i)
            glyf.u16(i * 4 + 3);
        glyf.u16(0); // no instructions
        for (int i = 0; i < points; ++i)
            glyf.u8(1); // on the curve, both coordinates as 16-bit deltas
        int previous = 0;
        for (const Box &box : boxes)
            for (const int x : {box.x0, box.x0, box.x1, box.x1}) {
                glyf.u16(x - previous);
                previous = x;
            }
        previous = 0;
        for (const Box &box : boxes)
            for (const int y : {box.y0, box.y1, box.y1, box.y0}) {
                glyf.u16(y - previous);
                previous = y;
            }
        while (glyf.data.size() % 4)
            glyf.u8(0);
    }
    loca.u32(quint32(glyf.data.size()));
    const int count = int(list.size());

    // Character map: runs of consecutive code points, which are consecutive
    // glyphs too since both are in order.
    struct Segment { int first, last, glyph; };
    QVector<Segment> segments;
    for (auto it = order.begin(); it != order.end(); ++it) {
        if (!segments.isEmpty() && segments.last().last + 1 == int(it.key()))
            segments.last().last = int(it.key());
        else
            segments.append({int(it.key()), int(it.key()), it.value()});
    }
    segments.append({0xFFFF, 0xFFFF, 0});
    const int segs = int(segments.size());
    int power = 1, selector = 0;
    while (power * 2 <= segs) { power *= 2; ++selector; }
    Writer cmap;
    cmap.u16(0).u16(1).u16(3).u16(1).u32(12);
    cmap.u16(4).u16(16 + segs * 8).u16(0).u16(segs * 2).u16(power * 2).u16(selector).u16((segs - power) * 2);
    for (const auto &s : segments) cmap.u16(s.last);
    cmap.u16(0);
    for (const auto &s : segments) cmap.u16(s.first);
    for (const auto &s : segments) cmap.u16(s.first == 0xFFFF ? 1 : s.glyph - s.first);
    for (int i = 0; i < segs; ++i) cmap.u16(0);

    Writer head, hhea, maxp, os2, post, name;
    head.u32(0x00010000).u32(0x00010000).u32(0).u32(0x5F0F3CF5).u16(0x000B).u16(em);
    head.u32(0).u32(0).u32(0).u32(0);
    head.u16(0).u16(-descent).u16(widest).u16(ascent).u16(0).u16(8).u16(2).u16(1).u16(0);
    hhea.u32(0x00010000).u16(ascent).u16(-descent).u16(0).u16(widest).u16(0).u16(0).u16(widest).u16(1).u16(0).u16(0);
    hhea.u16(0).u16(0).u16(0).u16(0).u16(0).u16(count);
    maxp.u32(0x00010000).u16(count).u16(maxPoints).u16(maxContours).u16(0).u16(0).u16(2);
    for (int i = 0; i < 8; ++i) maxp.u16(0);
    os2.u16(4).u16(5 * unit).u16(400).u16(5).u16(0);
    for (int i = 0; i < 10; ++i) os2.u16(unit);
    os2.u16(0);
    for (int i = 0; i < 10; ++i) os2.u8(0);
    os2.u32(0x7).u32(0).u32(0).u32(0); // Latin
    os2.data.append("OMAS");
    os2.u16(0x40).u16(0x20).u16(0xFFFD).u16(ascent).u16(-descent).u16(0).u16(ascent).u16(descent);
    os2.u32(0x3).u32(0).u16(5 * unit).u16(kBody * unit).u16(0).u16(' ').u16(1);
    post.u32(0x00030000).u32(0).u16(-unit).u16(unit).u32(0).u32(0).u32(0).u32(0).u32(0);
    const QList<QPair<int, QString>> names{{1, family}, {2, "Regular"}, {3, family}, {4, family}, {5, "1.0"},
                                           {6, QString(family).remove(' ')}};
    Writer strings;
    name.u16(0).u16(int(names.size())).u16(6 + int(names.size()) * 12);
    for (const auto &[id, text] : names) {
        name.u16(3).u16(1).u16(0x409).u16(id).u16(int(text.size()) * 2).u16(int(strings.data.size()));
        for (const QChar c : text)
            strings.u16(c.unicode());
    }
    name.data += strings.data;

    const QMap<QByteArray, QByteArray> tables{
        {"OS/2", os2.data}, {"cmap", cmap.data}, {"glyf", glyf.data}, {"head", head.data}, {"hhea", hhea.data},
        {"hmtx", hmtx.data}, {"loca", loca.data}, {"maxp", maxp.data}, {"name", name.data}, {"post", post.data}};
    const int tableCount = int(tables.size());
    Writer file;
    file.u32(0x00010000).u16(tableCount).u16(128).u16(3).u16(tableCount * 16 - 128);
    quint32 offset = quint32(12 + tableCount * 16);
    QByteArray body;
    qsizetype headAt = 0;
    for (auto it = tables.begin(); it != tables.end(); ++it) {
        file.data += it.key();
        file.u32(checksum(it.value())).u32(offset + quint32(body.size())).u32(quint32(it.value().size()));
        if (it.key() == "head")
            headAt = qsizetype(offset) + body.size();
        body += it.value();
        while (body.size() % 4)
            body.append('\0');
    }
    file.data += body;
    const quint32 adjust = 0xB1B0AFBAu - checksum(file.data);
    for (int i = 0; i < 4; ++i)
        file.data[headAt + 8 + i] = char(adjust >> (24 - i * 8) & 255);
    return file.data;
}
