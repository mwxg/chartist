#pragma once

#include <QImage>

class QFont;
class QString;

// rasterize the glyph into an image whose alpha channel records pixel coverage
QImage rasterizeGlyph(const QString &glyph, const QFont &font);