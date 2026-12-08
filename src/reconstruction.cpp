#include "reconstruction.h"

#include <algorithm>
#include <cmath>
#include <optional>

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

std::optional<QRgb> estimateGlyphColor(
    const QImage &target,
    const QImage &canvas,
    const QImage &mask,
    const QPoint &position
) {
    const QRect placement(position, mask.size());
    const QRect overlap = placement.intersected(canvas.rect());

    if (overlap.isEmpty()) {
        return std::nullopt;
    }

    double coverageSquaredSum = 0.0;
    double redSum = 0.0;
    double greenSum = 0.0;
    double blueSum = 0.0;

    for (int y = overlap.top(); y <= overlap.bottom(); ++y) {
        for (int x = overlap.left(); x <= overlap.right(); ++x) {
            const int alpha = qAlpha(mask.pixel(x - position.x(), y - position.y()));
            if (alpha == 0) {
                continue;
            }

            const double coverage = alpha / 255.0;
            const double remaining = 1.0 - coverage;
            const QRgb desired = target.pixelColor(x, y).rgb();
            const QRgb background = canvas.pixel(x, y);

            // subtract the part of the canvas that will still show through
            redSum += coverage * (qRed(desired) - remaining * qRed(background));
            greenSum += coverage * (qGreen(desired) - remaining * qGreen(background));
            blueSum += coverage * (qBlue(desired) - remaining * qBlue(background));
            coverageSquaredSum += coverage * coverage;
        }
    }

    if (coverageSquaredSum == 0.0) {
        return std::nullopt;
    }

    const auto fitChannel = [coverageSquaredSum](double sum) {
        const double fitted = std::clamp(sum / coverageSquaredSum, 0.0, 255.0);
        return static_cast<int>(std::lround(fitted));
    };

    return qRgb(fitChannel(redSum), fitChannel(greenSum), fitChannel(blueSum));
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

bool placeGlyphOnGrid(
    const QImage &target,
    QImage &canvas,
    const QImage &mask
) {
    if (target.isNull() || target.size() != canvas.size()
        || canvas.format() != QImage::Format_RGB32 || mask.isNull()) {
        return false;
    }

    // find the last position where the mask fits on each axis
    const int maxX = std::max(0, canvas.width() - mask.width());
    const int maxY = std::max(0, canvas.height() - mask.height());

    // use up to five distinct positions on each axis
    constexpr int gridIntervals = 4;
    const int xIntervals = std::min(gridIntervals, maxX);
    const int yIntervals = std::min(gridIntervals, maxY);

    qint64 bestScore = 0;
    QPoint bestPosition;
    QRgb bestColor = 0;

    for (int row = 0; row <= yIntervals; ++row) {
        const int y = static_cast<int>(
            qint64(row) * maxY / std::max(1, yIntervals)
        );

        for (int column = 0; column <= xIntervals; ++column) {
            const int x = static_cast<int>(
                qint64(column) * maxX / std::max(1, xIntervals)
            );

            const QPoint position(x, y);

            const auto estimatedColor = estimateGlyphColor(target, canvas, mask, position);
            if (!estimatedColor) {
                continue;
            }

            const qint64 score = scoreGlyphPlacement(target, canvas, mask, *estimatedColor, position);

            if (score > bestScore) {
                bestScore = score;
                bestPosition = position;
                bestColor = *estimatedColor;
            }
        }
    }

    if (bestScore == 0) {
        return false;
    }

    compositeGlyph(canvas, mask, bestColor, bestPosition);
    return true;
}
