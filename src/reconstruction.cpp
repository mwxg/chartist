#include "reconstruction.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QString>
#include <QRandomGenerator>
#include <QTransform>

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

struct GlyphCandidate {
    QPoint position;
    QRgb color;
    qint64 score;
};

std::optional<GlyphCandidate> evaluateGlyphPosition(
    const QImage &target,
    const QImage &canvas,
    const QImage &mask,
    const QPoint &position
) {
    const auto color = estimateGlyphColor(target, canvas, mask, position);
    if (!color) {
        return std::nullopt;
    }

    const qint64 score = scoreGlyphPlacement(target, canvas, mask, *color, position);
    return GlyphCandidate{position, *color, score};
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

bool placeGlyphRandomly(
    const QImage &target,
    QImage &canvas,
    const QList<QImage> &masks,
    int candidateCount
) {
    if (target.isNull() || target.size() != canvas.size()
        || canvas.format() != QImage::Format_RGB32 || masks.isEmpty()
        || candidateCount <= 0) {
        return false;
    }

    auto &random = *QRandomGenerator::global();

    std::optional<GlyphCandidate> best;
    QImage bestMask;

    for (int candidate = 0; candidate < candidateCount; ++candidate) {
        const QImage &baseMask = masks.at(random.bounded(static_cast<quint64>(masks.size())));
        const int angle = random.bounded(360);

        QImage mask = baseMask;
        if (angle != 0) {
            QTransform rotation;
            rotation.rotate(angle);
            mask = baseMask.transformed(rotation, Qt::SmoothTransformation);
        }

        if (mask.isNull()) {
            continue;
        }

        // choose a position using the rotated mask dimensions
        const int maxX = std::max(0, canvas.width() - mask.width());
        const int maxY = std::max(0, canvas.height() - mask.height());

        // include the last position on each axis
        const int x = random.bounded(maxX + 1);
        const int y = random.bounded(maxY + 1);
        const auto sampled = evaluateGlyphPosition(target, canvas, mask, QPoint(x, y));
        if (sampled && (!best || sampled->score > best->score)) {
            best = sampled;
            bestMask = mask;
        }
    }

    if (!best) {
        return false;
    }

    // refine position using the winning size and angle
    const QImage &mask = bestMask;
    const int maxX = std::max(0, canvas.width() - mask.width());
    const int maxY = std::max(0, canvas.height() - mask.height());
    int step = 8;
    while (step > 0) {
        const QPoint offsets[] = {
            QPoint(-step, 0),
            QPoint(step, 0),
            QPoint(0, -step),
            QPoint(0, step)
        };

        // compare every neighbor from the same starting position
        GlyphCandidate next = *best;
        for (const QPoint &offset : offsets) {
            const QPoint position = best->position + offset;
            if (position.x() < 0 || position.x() > maxX
                || position.y() < 0 || position.y() > maxY) {
                continue;
            }

            const auto neighbor = evaluateGlyphPosition(target, canvas, mask, position);
            if (neighbor && neighbor->score > next.score) {
                next = *neighbor;
            }
        }

        if (next.score > best->score) {
            best = next;
        } else {
            step /= 2;
        }
    }

    if (best->score <= 0) {
        return false;
    }

    compositeGlyph(canvas, mask, best->color, best->position);
    return true;
}
