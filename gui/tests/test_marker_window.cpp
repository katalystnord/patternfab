// The code marker window, driven by its own boxes.

#include "MarkerWindow.h"
#include "PreviewWidget.h"

#include <QApplication>
#include <QDir>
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
    MarkerWindow window;
    window.show();
    const auto whole = window.findChildren<QSpinBox *>();
    const auto lengths = window.findChildren<QDoubleSpinBox *>();
    auto *save = window.findChild<QPushButton *>();
    auto *preview = window.findChild<PreviewWidget *>();

    check(save->isEnabled() && preview->hasContent(), "it does not open on a sheet");
    // 20 mm of 300 mm, 2448 px wide
    check(onScreen(window).contains("163 px wide, which is large enough"), "how large they are in the picture is not on screen");

    lengths.at(1)->setValue(3000.0);
    check(onScreen(window).contains("16 px wide: readable, but small"), "a wide view does not say they are small");

    // Past the last number there is: refused in words, and not saved.
    whole.at(0)->setValue(247);
    check(!save->isEnabled() && !preview->hasContent(), "numbers there are not can be saved");
    check(onScreen(window).contains("0 to 249"), "the reason is not on screen");
    QTemporaryDir folder;
    window.save(folder.path());
    check(QDir(folder.path()).isEmpty(), "a refused sheet was saved");

    whole.at(0)->setValue(12);
    whole.at(1)->setValue(4);
    lengths.at(0)->setValue(7.5);
    window.save(folder.path());
    const QString stem = folder.filePath("markers-12-to-15-7.5mm");
    check(QFile::exists(stem + ".svg") && QFile::exists(stem + ".dxf") && QFile::exists(stem + ".png"),
          "the sheet on screen is not the one saved");
    check(onScreen(window).contains(QDir::toNativeSeparators(stem)), "it does not say where the sheet went");
    whole.at(1)->setValue(5);
    check(!onScreen(window).contains("Saved as"), "a changed sheet still says it was saved");
    window.save(stem + ".svg");
    check(onScreen(window).contains("Not saved"), "a sheet that could not be saved says nothing");

    // With a path it leaves a picture of itself there, for looking at.
    if (argc > 1) {
        whole.at(0)->setValue(0);
        whole.at(1)->setValue(6);
        lengths.at(0)->setValue(20.0);
        lengths.at(1)->setValue(300.0);
        app.processEvents();
        window.grab().save(argv[1]);
    }
    std::cout << (failures == 0 ? "All marker window checks passed\n" : "FAILED\n");
    return failures == 0 ? 0 : 1;
}
