#pragma once

#include <QMainWindow>
#include <QImage>
#include <QList>
#include <QFuture>
#include <QFutureWatcher>

class QLabel;
class QResizeEvent;
class QAction;
class QSpinBox;
class QTimer;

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

    QImage originalTargetImage;
    QImage targetImage;
    QImage reconstructionImage;

    QAction *placeGlyphAction = nullptr;

    void placeOneGlyph();

    QList<QImage> makeGlyphMasks() const;

    QAction *startAction = nullptr;
    QAction *stopAction = nullptr;
    QTimer *placementTimer = nullptr;
    QSpinBox *candidateCountSpinBox = nullptr;
    QSpinBox *placementLimitSpinBox = nullptr;

    QList<QImage> runMasks;
    int placedGlyphCount = 0;

    void startReconstruction();
    void stopReconstruction();
    void placeNextGlyph();
    void updatePlacementActions();

    QFuture<QImage> launchGlyphPlacement(const QList<QImage> &masks);

    QFutureWatcher<QImage> *placementWatcher = nullptr;
    bool reconstructionRunning = false;
    bool placementPending = false;
    bool discardPlacement = false;

    void beginPlacement(const QList<QImage> &masks);
    void finishPlacement();
};
