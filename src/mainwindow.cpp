#include "mainwindow.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QWidget>
#include <QLabel>
#include <QAction>
#include <QFileDialog>
#include <QImageReader>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPixmap>

MainWindow::MainWindow() {
    setWindowTitle(QApplication::applicationName());
    resize(800, 500);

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

    // give both panes the same horizontal stretch
    panesLayout->addLayout(targetLayout, 1);
    panesLayout->addLayout(reconstructionLayout, 1);
    setCentralWidget(centralWidget);

    auto *fileMenu = menuBar()->addMenu(tr("&File"));
    auto *openAction = fileMenu->addAction(tr("&Open Image…"));
    openAction->setShortcut(QKeySequence::Open);

    // use the same handler for the menu action and its keyboard shortcut
    connect(openAction, &QAction::triggered, this, &MainWindow::openImage);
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
    
    const QImage loadedImage = reader.read();

    if (loadedImage.isNull()) {
        QMessageBox::warning(this, tr("Could not open image"), reader.errorString());
        return;
    }

    // keep the full-resolution image and scale only the preview
    targetImage = loadedImage;
    targetPreview->setPixmap(QPixmap::fromImage(targetImage).scaled(
        targetPreview->contentsRect().size(),
        Qt::KeepAspectRatio,
        Qt::SmoothTransformation
    ));
}
