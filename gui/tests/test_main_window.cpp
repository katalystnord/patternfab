// The main window, on a screen of its own.
//
// NEGATIVE CHECKS (2026-12-31), each turned a case here red: exports offered before
// there is a pattern; places that cannot be made not counted; a PNG's resolution said
// to change a stamp; a stamp's height, and the bleed, not said to change a file; an
// unknown format let through; a tool in no menu; an icon that draws nothing; the
// pattern without its white sheet. 2027-01-01: a goal kept from the last pattern; a patch
// chosen and not used.

#include "Look.h"
#include "MainWindow.h"

#include <patternfab/MeasurementGoal.h>
#include <patternfab/VectorInput.h>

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
#include <QPlainTextEdit>
#include <QSpinBox>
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
    check(tools == 10, "a tool is missing from the toolbars");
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

    // A pattern drawn for a goal brings its patch and its goal; the sample has none and gets the usual ones.
    auto *patch = [&] {
        for (auto *spin : window.findChildren<QSpinBox *>()) {
            if (spin->suffix().contains("px")) {
                return spin;
            }
        }
        return static_cast<QSpinBox *>(nullptr);
    }();
    auto *movement = box(window, "Smallest movement to see:");
    const auto sees = [&] {
        for (auto *view : window.findChildren<QPlainTextEdit *>()) {
            if (view->toPlainText().contains("noise floor")) {
                return view->toPlainText();
            }
        }
        return QString();
    };
    check(patch->value() == 16 && movement->value() == 0.0 && !sees().contains("It sees movements"), "a goal nobody gave");
    patternfab::MeasurementRequest request;
    request.specimenWidthMm = 40.0;
    request.specimenHeightMm = 25.0;
    request.pixelsAcross = 800;
    request.smallestMovementMm = 0.0012;
    const patternfab::MeasurementPlan plan = patternfab::planMeasurement(request);
    const QString planned = folder.filePath("planned.json");
    patternfab::savePatternToVectorFile(patternfab::drawPlannedPattern(plan), planned.toStdString());
    window.loadPattern(planned);
    check(patch->value() == plan.subsetRadiusPx && std::abs(movement->value() - 1.2) < 1e-9, "the goal of the file is not used");
    check(sees().startsWith(QChar(0x2713)), "a pattern made for the goal does not reach it: " + sees().left(120).toStdString());
    patch->setValue(3);
    check(sees().startsWith(QChar(0x26A0)), "a patch of three pixels sees as much as one made for the goal");
    patch->setValue(plan.subsetRadiusPx);
    movement->setValue(0.3);
    check(sees().startsWith(QChar(0x26A0)) && sees().contains("larger subset radius"), "a goal missed is not said");
    if (!keep.isEmpty()) {
        movement->setValue(1.0);
        for (auto *t : window.findChildren<QTabWidget *>()) {
            t->setCurrentIndex(t->count() - 1);
        }
        app.processEvents();
        window.grab().save(keep + "/goal.png");
    }
    window.loadPattern(PATTERNFAB_EXAMPLE);
    check(patch->value() == 16 && movement->value() == 0.0, "the goal of the last pattern is kept");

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
