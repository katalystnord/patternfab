// The planning window, driven by its own boxes.
//
// NEGATIVE CHECKS (2027-01-01), both red: micrometers taken for millimeters; "Saved" left up after a change.

#include "PlanWindow.h"
#include "PreviewWidget.h"

#include <patternfab/VectorInput.h>

#include <QApplication>
#include <QDoubleSpinBox>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>

#include <iostream>

namespace {

int failures = 0;

void check(bool condition, const std::string &message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << "\n";
        failures++;
    }
}

QString onScreen(QWidget &window) {
    QString all;
    for (auto *label : window.findChildren<QLabel *>()) {
        all += label->text() + "\n";
    }
    return all;
}

} // namespace

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    PlanWindow window;
    window.show();
    const auto lengths = window.findChildren<QDoubleSpinBox *>();
    const auto counts = window.findChildren<QSpinBox *>();
    auto *movement = lengths.at(0), *width = lengths.at(1), *height = lengths.at(2), *speckle = lengths.at(3);
    auto *pixels = counts.at(0), *contrast = counts.at(1);
    auto *save = window.findChild<QPushButton *>();
    auto *preview = window.findChild<PreviewWidget *>();
    QTemporaryDir folder;

    // As it opens, a plan that can be drawn.
    check(save->isEnabled() && preview->hasContent(), "it does not open on a plan");
    check(onScreen(window).contains("subset radius of") && !onScreen(window).contains("best that can be done"),
          "the patch is not on screen, or the example cannot be reached");

    // The numbers in the boxes are the ones in the file, and it is told where it went.
    QString drawn;
    QObject::connect(&window, &PlanWindow::drawn, [&](const QString &path) { drawn = path; });
    movement->setValue(2.0);
    width->setValue(40.0);
    height->setValue(30.0);
    pixels->setValue(1200);
    speckle->setValue(0.3);
    contrast->setValue(50);
    const QString path = folder.filePath("p.json");
    check(window.save(path) && drawn == path, "the pattern is not handed on");
    const patternfab::Pattern pattern = patternfab::loadPatternFromVectorFile(path.toStdString());
    check(pattern.goal && std::abs(pattern.goal->smallestMovementMm - 0.002) < 1e-12, "micrometers are not millimeters");
    check(pattern.goal->conditions.contrast == 0.5, "the contrast is not in the file");
    check(pattern.params.specimenWidthMm == 40.0 && pattern.params.specimenHeightMm == 30.0
              && std::abs(pattern.params.imagingResolutionPxPerMm - 30.0) < 1e-12,
          "width, height or pixels are not in the file");
    double smallest = 1e9;
    for (const auto &dot : pattern.primitives) {
        smallest = std::min(smallest, 2.0 * dot.radiusXMm);
    }
    check(smallest >= 0.3 - 1e-3, "a speckle is smaller than can be made");
    check(onScreen(window).contains("Saved"), "it does not say it was saved");
    movement->setValue(3.0);
    check(!onScreen(window).contains("Saved"), "a changed plan still says it was saved");

    // Out of reach: said, with what would do, and the best can still be drawn.
    movement->setValue(0.05);
    check(onScreen(window).contains("pixels across") && onScreen(window).contains("best that can be done"),
          "a goal out of reach is not said");
    check(save->isEnabled(), "the best that can be done cannot be drawn");

    // Nothing that could be photographed: refused in words, and not saved.
    movement->setValue(5.0);
    pixels->setValue(12);
    check(!save->isEnabled() && !preview->hasContent() && onScreen(window).contains("Move the camera closer"),
          "a specimen twelve pixels wide is planned for");
    check(!window.save(folder.filePath("none.json")) && !QFile::exists(folder.filePath("none.json")), "a refused plan was saved");
    pixels->setValue(1200);
    check(!window.save(folder.path() + "/no/such/folder.json") && onScreen(window).contains("Not saved"),
          "a pattern that could not be saved says nothing");

    // With a path it leaves a picture of itself there, for looking at.
    if (argc > 1) {
        window.save(path);
        app.processEvents();
        window.grab().save(argv[1]);
    }
    std::cout << (failures == 0 ? "All planning window checks passed\n" : "FAILED\n");
    return failures == 0 ? 0 : 1;
}
