#include "reconstruction.h"

#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QString>

QImage rasterizeGlyph(const QString &glyph, const QFont &font) {
    if (glyph.isEmpty()) {
        return {};
    }

    // measure the text bounds relative to the baseline origin
    const QRect bounds = QFontMetrics(font).boundingRect(glyph);
    constexpr int padding = 2;

    QImage mask(
        bounds.width() + 2 * padding,
        bounds.height() + 2 * padding,
        QImage::Format_ARGB32_Premultiplied
    );

    if (mask.isNull()) {
        return {};
    }

    // start with zero coverage everywhere
    mask.fill(Qt::transparent);

    // end painting before returning the mask
    {
        QPainter painter(&mask);
        painter.setFont(font);
        painter.setPen(Qt::white);
        // preserve partial coverage along glyph edges
        painter.setRenderHint(QPainter::TextAntialiasing);

        // move the glyph bounds inside the transparent border
        const QPoint baseline = QPoint(padding, padding) - bounds.topLeft();
        painter.drawText(baseline, glyph);
    }

    return mask;
}
