#pragma once

#include <QMainWindow>
#include <QImage>

class QLabel;
class QResizeEvent;
class QAction;

class MainWindow : public QMainWindow {
public:
    MainWindow();

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QLabel *targetPreview;
    QLabel *reconstructionPreview;

    void openImage();
    void updatePreviews();

    QImage targetImage;
    QImage reconstructionImage;

    QAction *placeGlyphAction = nullptr;

    void placeOneGlyph();

    // apply the best improving glyph placement on the grid and refresh the preview
    // return true if a glyph was placed
    bool tryPlaceGlyph(const QImage &mask, QRgb color);
};