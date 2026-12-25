#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVector>

#include <string>
#include <vector>

// The pixel font, read from the drawings in data/font.txt and turned into a
// TrueType font in memory, so there is no font file to ship and scenes can
// write with the same letters in sand.
class PixelFont {
public:
    static constexpr int kTop = 3;     // rows above a capital, for its accent
    static constexpr int kBody = 7;
    static constexpr int kBottom = 2;
    static constexpr int kRows = kTop + kBody + kBottom; // also the em, in pixels

    struct Glyph {
        int width = 0;
        QVector<quint16> rows; // kRows of them, bit 0 is the leftmost column
    };

    explicit PixelFont(const QString &drawings);

    bool has(char32_t code) const { return m_glyphs.contains(code); }
    const QHash<char32_t, Glyph> &glyphs() const { return m_glyphs; }
    // The code point an icon got, in the private use area.
    char32_t icon(const QString &name) const { return m_icons.value(name); }
    const QHash<QString, char32_t> &icons() const { return m_icons; }

    // A line of text as rows of '#' and ' ', for writing with elements.
    std::vector<std::string> write(const QString &text) const;
    QByteArray trueType(const QString &family) const;

private:
    void addAccented();

    QHash<char32_t, Glyph> m_glyphs;
    QHash<QString, char32_t> m_icons;
};
