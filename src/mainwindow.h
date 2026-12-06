#pragma once

#include <QMainWindow>
#include <QImage>

class QLabel;

class MainWindow : public QMainWindow {
public:
    MainWindow();

private:
    QLabel *targetPreview;
    QLabel *reconstructionPreview;

    void openImage();

    QImage targetImage;
};