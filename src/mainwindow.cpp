#include "mainwindow.h"
#include "reconstruction.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QWidget>
#include <QLabel>
#include <QAction>
#include <QDockWidget>
#include <QFileDialog>
#include <QFormLayout>
#include <QImageReader>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPixmap>
#include <QFont>
#include <QSpinBox>
#include <QSizePolicy>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QtConcurrentRun>

MainWindow::MainWindow() {
    setWindowTitle(QApplication::applicationName());
    resize(1500, 800);

    auto *centralWidget = new QWidget(this);
    auto *panesLayout = new QHBoxLayout(centralWidget);

    // stack the heading above the target preview
    auto *targetLayout = new QVBoxLayout;
    targetLayout->addWidget(new QLabel("Target", centralWidget));

    targetPreview = new QLabel(centralWidget);
    targetPreview->setAlignment(Qt::AlignCenter);
    targetPreview->setFrameShape(QFrame::StyledPanel);
    targetLayout->addWidget(targetPreview, 1);

    // mirror the target pane for the reconstruction preview
    auto *reconstructionLayout = new QVBoxLayout;
    reconstructionLayout->addWidget(new QLabel("Reconstruction", centralWidget));

    reconstructionPreview = new QLabel(centralWidget);
    reconstructionPreview->setAlignment(Qt::AlignCenter);
    reconstructionPreview->setFrameShape(QFrame::StyledPanel);
    reconstructionLayout->addWidget(reconstructionPreview, 1);

    // let the panes shrink even when they hold larger pixmaps
    targetPreview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    reconstructionPreview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);

    // give both panes the same horizontal stretch
    panesLayout->addLayout(targetLayout, 1);
    panesLayout->addLayout(reconstructionLayout, 1);
    setCentralWidget(centralWidget);

    auto *fileMenu = menuBar()->addMenu(tr("&File"));
    auto *openAction = fileMenu->addAction(tr("&Open Image…"));
    openAction->setShortcut(QKeySequence::Open);

    // use the same handler for the menu action and its keyboard shortcut
    connect(openAction, &QAction::triggered, this, &MainWindow::openImage);

    auto *reconstructionMenu = menuBar()->addMenu(tr("&Reconstruction"));
    placeGlyphAction = reconstructionMenu->addAction(tr("&Place One Glyph"));
    placeGlyphAction->setEnabled(false);

    connect(placeGlyphAction, &QAction::triggered, this, &MainWindow::placeOneGlyph);

    startAction = reconstructionMenu->addAction(tr("&Start"));
    stopAction = reconstructionMenu->addAction(tr("S&top")); // use t as mnemonic cause start already uses s

    placementTimer = new QTimer(this);
    placementTimer->setInterval(100);
    placementTimer->setSingleShot(true);

    connect(startAction, &QAction::triggered, this, &MainWindow::startReconstruction);
    connect(stopAction, &QAction::triggered, this, [this] {
        stopReconstruction();
        statusBar()->showMessage(tr("Stopped after %n placements(s).", nullptr, placedGlyphCount));
    });
    connect(placementTimer, &QTimer::timeout, this, &MainWindow::placeNextGlyph);

    auto *settingsDock = new QDockWidget(tr("Reconstruction Settings"), this);
    auto *settingsPanel = new QWidget(settingsDock);
    auto *sidebarLayout = new QVBoxLayout(settingsPanel);
    auto *settingsLayout = new QFormLayout;
    sidebarLayout->addLayout(settingsLayout);

    candidateCountSpinBox = new QSpinBox(settingsPanel);
    candidateCountSpinBox->setRange(1, 1000);
    candidateCountSpinBox->setValue(200);
    settingsLayout->addRow(tr("Candidates per glyph"), candidateCountSpinBox);

    placementLimitSpinBox = new QSpinBox(settingsPanel);
    placementLimitSpinBox->setRange(1, 10000);
    placementLimitSpinBox->setValue(1000);
    settingsLayout->addRow(tr("Glyphs per run"), placementLimitSpinBox);

    auto *startButton = new QToolButton(settingsPanel);
    startButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    startButton->setDefaultAction(startAction);
    startButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    sidebarLayout->addWidget(startButton);

    auto *stopButton = new QToolButton(settingsPanel);
    stopButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    stopButton->setDefaultAction(stopAction);
    stopButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    sidebarLayout->addWidget(stopButton);
    sidebarLayout->addStretch();

    settingsDock->setWidget(settingsPanel);
    addDockWidget(Qt::RightDockWidgetArea, settingsDock);

    auto *toggleSettingsAction = settingsDock->toggleViewAction();
    toggleSettingsAction->setText(tr("Settings Panel"));
    reconstructionMenu->addAction(toggleSettingsAction);

    placementWatcher = new QFutureWatcher<QImage>(this);
    connect(
        placementWatcher,
        &QFutureWatcher<QImage>::finished,
        this,
        &MainWindow::finishPlacement
    );

    updatePlacementActions();
}

void MainWindow::openImage() {
    const QString filePath = QFileDialog::getOpenFileName(
        this,
        tr("Open Image"),
        QString(),
        tr("Images (*.png *.jpg *.jpeg);;All files (*)")
    );

    // keep the current target if the file picker is canceled
    if (filePath.isEmpty()) {
        return;
    }

    QImageReader reader(filePath);

    // respect the orientation stored in the image metadata
    reader.setAutoTransform(true);
    
    const QImage originalImage = reader.read();

    if (originalImage.isNull()) {
        QMessageBox::warning(this, tr("Could not open image"), reader.errorString());
        return;
    }

    constexpr int maxWorkingEdge = 512;
    QImage workingImage = originalImage;

    if (originalImage.width() > maxWorkingEdge || originalImage.height() > maxWorkingEdge) {
        // fit the target within the working resolution
        workingImage = originalImage.scaled(
            maxWorkingEdge,
            maxWorkingEdge,
            Qt::KeepAspectRatio,
            Qt::SmoothTransformation
        );

        if (workingImage.isNull()) {
            QMessageBox::warning(this, tr("Could not resize image"), tr("The working image could not be created."));
            return;
        }
    }

    QImage blankCanvas(workingImage.size(), QImage::Format_RGB32);
    if (blankCanvas.isNull()) {
        QMessageBox::warning(
            this,
            tr("Could not create canvas"),
            tr("There was not enough memory to create the reconstruction canvas.")
        );
        return;
    }

    qint64 redSum = 0;
    qint64 greenSum = 0;
    qint64 blueSum = 0;

    for (int y = 0; y < workingImage.height(); ++y) {
        for (int x = 0; x < workingImage.width(); ++x) {
            const QRgb pixel = workingImage.pixelColor(x, y).rgb();
            redSum += qRed(pixel);
            greenSum += qGreen(pixel);
            blueSum += qBlue(pixel);
        }
    }

    const qint64 pixelCount = qint64(workingImage.width()) * workingImage.height();

    // round each channel average to the nearest integer
    const int red = static_cast<int>((redSum + pixelCount / 2) / pixelCount);
    const int green = static_cast<int>((greenSum + pixelCount / 2) / pixelCount);
    const int blue = static_cast<int>((blueSum + pixelCount / 2) / pixelCount);
    blankCanvas.fill(qRgb(red, green, blue));

    stopReconstruction();

    // replace the preview source and working images together
    originalTargetImage = originalImage;
    targetImage = workingImage;
    reconstructionImage = blankCanvas;
    statusBar()->clearMessage();
    updatePlacementActions();
    updatePreviews();
}

void MainWindow::updatePreviews() {
    if (originalTargetImage.isNull()) {
        return;
    }

    // fit both images within the space available in both panes
    const QSize previewSize = targetPreview->contentsRect().size().boundedTo(
        reconstructionPreview->contentsRect().size()
    );

    if (previewSize.isEmpty()) {
        return;
    }

    targetPreview->setPixmap(QPixmap::fromImage(originalTargetImage.scaled(
        previewSize, Qt::KeepAspectRatio, Qt::SmoothTransformation
    )));
    reconstructionPreview->setPixmap(QPixmap::fromImage(reconstructionImage.scaled(
        previewSize, Qt::KeepAspectRatio, Qt::SmoothTransformation
    )));
}

void MainWindow::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    updatePreviews();
}

void MainWindow::placeOneGlyph() {
    const QList<QImage> masks = makeGlyphMasks();
    if (masks.isEmpty()) {
        statusBar()->showMessage(tr("Could not rasterize the glyph."), 3000);
        return;
    }

    statusBar()->showMessage(tr("Searching for a glyph placement…"));
    beginPlacement(masks);
}

void MainWindow::beginPlacement(const QList<QImage> &masks) {
    placementPending = true;
    discardPlacement = false;
    updatePlacementActions();

    placementWatcher->setFuture(launchGlyphPlacement(masks));
}

void MainWindow::finishPlacement() {
    placementPending = false;
    updatePlacementActions();

    if (discardPlacement) {
        return;
    }

    const QImage result = placementWatcher->result();
    if (result.isNull()) {
        if (reconstructionRunning) {
            stopReconstruction();
            statusBar()->showMessage(
                tr("No improving placement found after %n placement(s).", nullptr, placedGlyphCount)
            );
        } else {
            statusBar()->showMessage(tr("No improving placement found."));
        }
        return;
    }

    reconstructionImage = result;
    updatePreviews();
    if (!reconstructionRunning) {
        statusBar()->clearMessage();
        return;
    }

    ++placedGlyphCount;
    if (placedGlyphCount >= placementLimitSpinBox->value()) {
        stopReconstruction();
        statusBar()->showMessage(
            tr("Reached the limit of %n placement(s).", nullptr, placedGlyphCount)
        );
        return;
    }

    statusBar()->showMessage(tr("Placed %n glyph(s).", nullptr, placedGlyphCount));
    placementTimer->start();
}

QFuture<QImage> MainWindow::launchGlyphPlacement(const QList<QImage> &masks) {
    const int candidateCount = candidateCountSpinBox->value();

    return QtConcurrent::run(
        [target = targetImage, canvas = reconstructionImage, masks, candidateCount]() mutable {
            if (!placeGlyphRandomly(target, canvas, masks, candidateCount)) {
                return QImage{};
            }

            return canvas;
        }
    );
}

void MainWindow::updatePlacementActions() {
    const bool hasCanvas = !reconstructionImage.isNull();
    const bool running = reconstructionRunning;
    const bool busy = running || placementPending;

    placeGlyphAction->setEnabled(hasCanvas && !busy);
    startAction->setEnabled(hasCanvas && !busy);
    stopAction->setEnabled(running);
    candidateCountSpinBox->setEnabled(!busy);
    placementLimitSpinBox->setEnabled(!busy);
}

void MainWindow::startReconstruction() {
    runMasks = makeGlyphMasks();
    if (runMasks.isEmpty()) {
        statusBar()->showMessage(tr("Could not rasterize the glyph."));
        return;
    }

    placedGlyphCount = 0;
    reconstructionRunning = true;
    statusBar()->clearMessage();
    placementTimer->start();
    updatePlacementActions();
}

void MainWindow::placeNextGlyph() {
    if (reconstructionRunning && !placementPending) {
        beginPlacement(runMasks);
    }
}

void MainWindow::stopReconstruction() {
    placementTimer->stop();
    reconstructionRunning = false;
    // keep the worker's result off a stopped or replaced canvas
    discardPlacement = placementPending;
    runMasks.clear();
    updatePlacementActions();
}

QList<QImage> MainWindow::makeGlyphMasks() const {
    constexpr int minGlyphPixels = 4;
    constexpr int maxGlyphPixels = 256;

    QList<QImage> masks;
    QFont glyphFont = font();

    for (int pixelSize = minGlyphPixels; pixelSize <= maxGlyphPixels; pixelSize++) {
        glyphFont.setPixelSize(pixelSize);
        const QImage mask = rasterizeGlyph(QStringLiteral("我"), glyphFont);
        if (!mask.isNull()) {
            masks.append(mask);
        }
    }

    return masks;
}
