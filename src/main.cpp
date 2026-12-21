
#include "window.h"
#include <QApplication>
#include <QScreen>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("DeedTrip");
    Window game;
    QSize screen = app.primaryScreen()->availableSize();
    QSize size(1320, 820);
    if (screen.width() < 1400 || screen.height() < 900)
        size.scale(screen.width() - 36, screen.height() - 65, Qt::KeepAspectRatio);
    game.resize(size);
    game.show();
    return app.exec();
}
