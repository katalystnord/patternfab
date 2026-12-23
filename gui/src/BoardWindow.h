#pragma once

#include <patternfab/CalibrationBoard.h>

#include <QWidget>

#include <optional>

class NoteLabel;
class PreviewWidget;
class QDoubleSpinBox;
class QPushButton;
class QSpinBox;
class QTemporaryDir;

// File > Make calibration board: three numbers in, a drawing, what to know about
// it, and the files for making it. A board that cannot be read is refused here,
// in core's own words, and cannot be saved.
class BoardWindow : public QWidget {
    Q_OBJECT

public:
    explicit BoardWindow(QWidget *parent = nullptr);
    ~BoardWindow() override;

    // What the button does once a folder has been chosen.
    void save(const QString &folder);

private:
    void refresh();

    std::optional<patternfab::CalibrationBoard> board_;
    QTemporaryDir *drawing_;

    QSpinBox *columns_ = nullptr;
    QSpinBox *rows_ = nullptr;
    QDoubleSpinBox *spacing_ = nullptr;
    QSpinBox *cameraWidth_ = nullptr;
    QSpinBox *dpi_ = nullptr;
    NoteLabel *note_ = nullptr;
    NoteLabel *saved_ = nullptr;
    QPushButton *save_ = nullptr;
    PreviewWidget *preview_ = nullptr;
};
