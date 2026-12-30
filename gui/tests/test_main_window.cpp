// The main window, on a screen of its own.
//
// NEGATIVE CHECKS (2026-12-31), each turned a case here red: exports offered before
// there is a pattern; places that cannot be made not counted; a PNG's resolution said
// to change a stamp; a stamp's height, and the bleed, not said to change a file; an
// unknown format let through; a tool in no menu; an icon that draws nothing; the
// pattern without its white sheet.

#include "Look.h"
#include "MainWindow.h"

#include <QVTKOpenGLNativeWidget.h>

#include <QAction>
#include <QApplication>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QImage>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QSurfaceFormat>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QToolBar>

#include <algorithm>
#include <iostream>

namespace {

int failures = 0;

void check(bool condition, const std::string &message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << "\n";
        failures++;
    }
}

// How much of a picture is strongly colored.
double colored(const QImage &image) {
    int count = 0;
    for (int y = 0; y < image.height(); y++) {
        for (int x = 0; x < image.width(); x++) {
            count += image.pixelColor(x, y).hsvSaturation() > 120;
        }
    }
    return double(count) / std::max(1, image.width() * image.height());
}

QDoubleSpinBox *box(MainWindow &window, const QString &label) {
    for (auto *form : window.findChildren<QFormLayout *>()) {
        for (int i = 0; i < form->rowCount(); i++) {
            auto *name = form->itemAt(i, QFormLayout::LabelRole);
            if (name && qobject_cast<QLabel *>(name->widget())->text() == label) {
                return qobject_cast<QDoubleSpinBox *>(form->itemAt(i, QFormLayout::FieldRole)->widget());
            }
        }
    }
    return nullptr;
}

} // namespace

int main(int argc, char *argv[]) {
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    applyLook(app);
    QTemporaryDir folder;
    const QString keep = qEnvironmentVariable("PATTERNFAB_PICTURES");
    MainWindow window;
    window.show();
    app.processEvents();
    if (!keep.isEmpty()) {
        window.grab().save(keep + "/begin.png");
    }
    auto *next = window.findChild<QLabel *>("nextStep");
    check(next->text().contains("open a pattern"), "it does not say how to begin");
    check(!window.windowIcon().pixmap(32, 32).isNull(), "the window has no icon");

    // Every tool has an icon that draws something, says its name, and stands in a menu.
    int tools = 0;
    QList<QAction *> inMenus;
    for (QAction *menu : window.menuBar()->actions()) {
        inMenus += menu->menu()->actions();
    }
    for (auto *bar : window.findChildren<QToolBar *>()) {
        for (QAction *action : bar->actions()) {
            tools++;
            const std::string name = action->text().toStdString();
            check(!action->icon().pixmap(24, 24).toImage().convertToFormat(QImage::Format_ARGB32).allGray(),
                  name + ": its icon draws nothing");
            check(!action->toolTip().isEmpty() && !action->toolTip().contains(QChar(0x2026)), name + ": no name under the pointer");
            check(inMenus.contains(action), name + ": in no menu");
        }
    }
    check(tools == 9, "a tool is missing from the toolbars");
    const auto exports = [&] {
        int enabled = 0;
        for (QAction *action : inMenus) {
            enabled += action->text().startsWith("Export") && action->isEnabled();
        }
        return enabled;
    };
    check(exports() == 0, "one can export before there is a pattern");

    window.loadPattern(PATTERNFAB_EXAMPLE);
    check(exports() == 4, "not every format can be exported");
    check(next->text().startsWith("Next: export") || next->text().contains("cannot be made"), "no next step for a pattern");
    box(window, "Smallest feature:")->setValue(10.0);
    check(next->text().contains("cannot be made"), "a pattern that cannot be made is not said");
    box(window, "Smallest feature:")->setValue(0.0);
    box(window, "Narrowest bridge:")->setValue(0.0);
    check(next->text().startsWith("Next: export"), "a pattern that can be made is not said");

    // Each format is written, and a change that decides it is said; one that does not is not.
    for (const QString kind : {"svg", "dxf", "png", "stl"}) {
        const QString path = folder.filePath("p." + kind);
        window.exportTo(path);
        check(QFileInfo(path).size() > 1000, kind.toStdString() + " is not written");
        check(next->text().startsWith("p." + kind + " is exported"), kind.toStdString() + ": the export is not said");
    }
    auto *dpi = box(window, "PNG resolution:");
    dpi->setValue(300.0);
    check(next->text().contains("is exported"), "the resolution of a PNG is said to change a stamp");
    box(window, "Stamp bump height:")->setValue(1.0);
    check(next->text().contains("changed since p.stl"), "a stamp that no longer matches is not said");
    window.exportTo(folder.filePath("p.svg"));
    box(window, "Bleed compensation:")->setValue(0.01);
    check(next->text().contains("changed since p.svg"), "bleed decides every file");
    bool refused = false;
    try {
        window.exportTo(folder.filePath("p.doc"));
    } catch (const std::exception &) {
        refused = true;
    }
    check(refused, "a format nobody knows is written");

    // The pictures, each on its own tab. PATTERNFAB_PICTURES=folder keeps them, to be looked at.
    auto *tabs = [&] {
        for (auto *t : window.findChildren<QTabWidget *>()) {
            if (t->tabText(0) == "Pattern") {
                return t;
            }
        }
        return static_cast<QTabWidget *>(nullptr);
    }();
    for (int i = 0; i < tabs->count(); i++) {
        tabs->setCurrentIndex(i);
        app.processEvents();
        const QString path = folder.filePath("picture.png");
        check(window.savePicture(path), "picture " + std::to_string(i) + " is not saved");
        // Only the noise floor is a map in colors.
        check((colored(QImage(path)) > 0.1) == (i == 2), "picture " + std::to_string(i) + " has the wrong colors");
        if (i == 0) {
            // The pattern lies on a white sheet, as it will be printed: black dots on a
            // dark ground could not be judged.
            const QImage image(path);
            int white = 0;
            for (int x = 0; x < image.width(); x++) {
                white += image.pixelColor(x, image.height() / 2).lightness() > 240;
            }
            check(white > image.width() / 2, "the pattern is not drawn on a white sheet");
        }
        if (!keep.isEmpty()) {
            app.processEvents();
            window.grab().save(keep + "/window" + QString::number(i) + ".png");
        }
    }
    if (failures == 0) {
        std::cout << "The main window: all passed\n";
    }
    return failures == 0 ? 0 : 1;
}
