#include "mainwindow.h"

#include <QApplication>
#include <QLabel>

MainWindow::MainWindow() {
    setWindowTitle(QApplication::applicationName());
    resize(800, 500);

    auto *message = new QLabel("ASCII preview will appear here.");
    message->setAlignment(Qt::AlignCenter);
    setCentralWidget(message);
}