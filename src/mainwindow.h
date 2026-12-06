#pragma once

#include <QMainWindow>

class QLabel;

class MainWindow : public QMainWindow {
public:
    MainWindow();

private:
    QLabel *targetPreview;
    QLabel *reconstructionPreview;
};