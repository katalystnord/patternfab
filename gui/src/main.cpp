#include "Look.h"
#include "MainWindow.h"

#include <QVTKOpenGLNativeWidget.h>

#include <patternfab/Core.h>

#include <QApplication>
#include <QSurfaceFormat>

#include <iostream>
#include <string>

int main(int argc, char *argv[]) {
    // Before Qt, so that it answers without a screen.
    if (argc == 2 && std::string(argv[1]) == "--version") {
        std::cout << "PatternFab " << patternfab::coreVersion() << std::endl;
        return 0;
    }

    // Required before any QVTKOpenGLNativeWidget is constructed: it fixes the
    // OpenGL context format the embedded VTK render window shares.
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("PatternFab"));
    QGuiApplication::setDesktopFileName(QStringLiteral("patternfab"));
    applyLook(app);

    MainWindow window;
    window.show();

    // patternfab-gui <pattern.json> opens that pattern straight away. Loaded
    // after show() so that a failure reports itself in a dialog over a real
    // window rather than against nothing.
    const QStringList args = QApplication::arguments();
    if (args.size() > 1) {
        window.loadPattern(args.at(1));
    }

    return app.exec();
}
