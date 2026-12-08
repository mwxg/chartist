#include "reconstruction.h"

#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QString>

namespace {

// blend one pixel of bg with one pixel of glyph
QRgb blendPixel(QRgb background, QRgb color, int alpha) {
    const int remaining = 255 - alpha;

    // round each blended channel to the nearest integer
    const int red = (qRed(color) * alpha + qRed(background) * remaining + 127) / 255;
    const int green = (qGreen(color) * alpha + qGreen(background) * remaining + 127) / 255;
    const int blue = (qBlue(color) * alpha + qBlue(background) * remaining + 127) / 255;

    return qRgb(red, green, blue);
}

// how close pixel is to target color
int squaredRgbError(QRgb pixel, QRgb target) {
    const int red = qRed(pixel) - qRed(target);
    const int green = qGreen(pixel) - qGreen(target);
    const int blue = qBlue(pixel) - qBlue(target);

    return red * red + green * green + blue * blue;
}

} // namespace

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

void compositeGlyph(
    QImage &canvas,
    const QImage &mask,
    QRgb color,
    const QPoint &position
) {
    if (canvas.format() != QImage::Format_RGB32 || mask.isNull()) {
        return;
    }

    // limit the blend to pixels inside the canvas
    const QRect placement(position, mask.size());
    const QRect overlap = placement.intersected(canvas.rect());

    if (overlap.isEmpty()) {
        return;
    }

    for (int y = overlap.top(); y <= overlap.bottom(); y++) {
        for (int x = overlap.left(); x <= overlap.right(); x++) {
            // map the canvas pixel back to the original mask
            const int alpha = qAlpha(mask.pixel(x - position.x(), y - position.y()));
            if (alpha == 0) {
                continue;
            }

            const QRgb background = canvas.pixel(x, y);
            const int remaining = 255 - alpha;

            // blend each channel and round to the nearest integer
            const int red = (qRed(color) * alpha + qRed(background) * remaining + 127) / 255;
            const int green = (qGreen(color) * alpha + qGreen(background) * remaining + 127) / 255;
            const int blue = (qBlue(color) * alpha + qBlue(background) * remaining + 127) / 255;

            canvas.setPixel(x, y, qRgb(red, green, blue));
        }
    }
}

qint64 scoreGlyphPlacement(
    const QImage &target,
    const QImage &canvas,
    const QImage &mask,
    QRgb color,
    const QPoint &position
) {
    if (target.isNull() || target.size() != canvas.size()
        || canvas.format() != QImage::Format_RGB32 || mask.isNull()) {
            return 0;
    }

    // score only the part of the mask inside the canvas
    const QRect placement(position, mask.size());
    const QRect overlap = placement.intersected(canvas.rect());

    if (overlap.isEmpty()) {
        return 0;
    }

    qint64 improvement = 0;

    for (int y = overlap.top(); y <= overlap.bottom(); y++) {
        for (int x = overlap.left(); x <= overlap.right(); x++) {
            // map canvas coordinates back to the mask using the original placement
            const int alpha = qAlpha(mask.pixel(x - position.x(), y - position.y()));

            if (alpha == 0) {
                continue;
            }

            const QRgb desired = target.pixelColor(x, y).rgb();
            const QRgb before = canvas.pixel(x, y);
            // predict the compositor's pixel value without changing the canvas
            const QRgb after = blendPixel(before, color, alpha);

            // add any error reduction and subtract any error increase
            improvement += squaredRgbError(before, desired) - squaredRgbError(after, desired);
        }
    }

    return improvement;
}
