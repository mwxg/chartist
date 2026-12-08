#pragma once

#include <QImage>

class QFont;
class QString;
class QPoint;

// rasterize the glyph into an image whose alpha channel records pixel coverage
QImage rasterizeGlyph(const QString &glyph, const QFont &font);

// blend glyph coverage into an opaque rgb32 canvas
void compositeGlyph(
    QImage &canvas,
    const QImage &mask,
    QRgb color,
    const QPoint &position
);

// return the reduction in squared rgb error for a proposed placement
qint64 scoreGlyphPlacement(
    const QImage &target,
    const QImage &canvas,
    const QImage &mask,
    QRgb color,
    const QPoint &position
);

// try a small grid and apply the best placement if it improves the match
bool placeGlyphOnGrid(
    const QImage &target,
    QImage &canvas,
    const QImage &mask,
    QRgb color
);