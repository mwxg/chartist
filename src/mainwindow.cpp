#include "mainwindow.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QWidget>
#include <QLabel>

MainWindow::MainWindow() {
    setWindowTitle(QApplication::applicationName());
    resize(800, 500);

    auto *centralWidget = new QWidget(this);
    auto *panesLayout = new QHBoxLayout(centralWidget);

    auto *targetLayout = new QVBoxLayout;
    targetLayout->addWidget(new QLabel("Target", centralWidget));

    targetPreview = new QLabel(centralWidget);
    targetPreview->setAlignment(Qt::AlignCenter);
    targetPreview->setFrameShape(QFrame::StyledPanel);
    targetLayout->addWidget(targetPreview, 1);

    auto *reconstructionLayout = new QVBoxLayout;
    reconstructionLayout->addWidget(new QLabel("Reconstruction", centralWidget));

    reconstructionPreview = new QLabel(centralWidget);
    reconstructionPreview->setAlignment(Qt::AlignCenter);
    reconstructionPreview->setFrameShape(QFrame::StyledPanel);
    reconstructionLayout->addWidget(reconstructionPreview, 1);

    panesLayout->addLayout(targetLayout, 1);
    panesLayout->addLayout(reconstructionLayout, 1);
    setCentralWidget(centralWidget);
}