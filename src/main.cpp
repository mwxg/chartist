#include <QApplication>
#include <QLabel>
#include <QMainWindow>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("Chartist");

    QMainWindow window;
    window.setWindowTitle(QApplication::applicationName());
    window.resize(800, 500);

    auto *message = new QLabel("ASCII preview will appear here.");
    message->setAlignment(Qt::AlignCenter);
    window.setCentralWidget(message);
    window.show();

    return app.exec();
}
