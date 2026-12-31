// The board window, driven by its own boxes.
//
// NEGATIVE CHECKS (2026-12-24), each turned a case here red: a refused board
// still saved; its picture left up; "Saved" left up after a change; a number
// not reaching the board; columns and rows swapped; a failure to save not said.

#include "BoardWindow.h"
#include "PreviewWidget.h"

#include <patternfab/CalibrationBoard.h>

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
    BoardWindow window;
    window.show();
    const auto boxes = window.findChildren<QSpinBox *>();
    auto *spacing = window.findChild<QDoubleSpinBox *>();
    auto *save = window.findChild<QPushButton *>();
    auto *preview = window.findChild<PreviewWidget *>();

    // As it opens, it is a board that can be made.
    check(save->isEnabled() && preview->hasContent(), "it does not open on a board");
    check(onScreen(window).contains("CFAEF2C3"), "the id is not on screen");
    check(onScreen(window).contains("110 mm and 80 mm"), "what to measure is not on screen");

    // One nobody could read is refused in words, and cannot be saved.
    boxes.at(0)->setValue(9);
    check(!save->isEnabled() && !preview->hasContent(), "a board as high as it is wide can be saved");
    check(onScreen(window).contains("more columns than rows"), "the reason is not on screen");
    check(!onScreen(window).contains("CFAEF2C3"), "the board before it is still on screen");
    QTemporaryDir folder;
    window.save(folder.path());
    check(QDir(folder.path()).isEmpty(), "a refused board was saved");

    // The numbers in the boxes are the ones in the file.
    boxes.at(0)->setValue(10);
    boxes.at(1)->setValue(7);
    spacing->setValue(4.5);
    window.save(folder.path());
    const auto board = patternfab::designBoard(10, 7, 4.5);
    const QString stem = folder.filePath("board-" + QString::fromStdString(patternfab::boardId(board)));
    QFile file(stem + ".json");
    check(file.open(QIODevice::ReadOnly) && file.readAll().toStdString() == patternfab::boardFile(board),
          "the file saved is not that of the board on screen");
    check(QFile::exists(stem + ".dxf"), "no drawing was saved");
    check(onScreen(window).contains(QDir::toNativeSeparators(stem)), "it does not say where the board went");

    // "Saved" belongs to the board that was saved.
    spacing->setValue(5.0);
    check(!onScreen(window).contains("Saved as"), "a changed board still says it was saved");

    // Somewhere it cannot be written.
    window.save(stem + ".json");
    check(onScreen(window).contains("Not saved"), "a board that could not be saved says nothing");

    // With a path it leaves a picture of itself there, for looking at.
    if (argc > 1) {
        boxes.at(0)->setValue(12);
        boxes.at(1)->setValue(9);
        spacing->setValue(10.0);
        window.save(folder.path());
        app.processEvents();
        window.grab().save(argv[1]);
    }
    std::cout << (failures == 0 ? "All board window checks passed\n" : "FAILED\n");
    return failures == 0 ? 0 : 1;
}
