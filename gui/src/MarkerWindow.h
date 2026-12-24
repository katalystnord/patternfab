#pragma once

#include <patternfab/MarkerSheet.h>

#include <QWidget>

#include <optional>

class NoteLabel;
class PreviewWidget;
class QDoubleSpinBox;
class QPushButton;
class QSpinBox;
class QTemporaryDir;

// File > Make code markers: which numbers and how large, a drawing, whether the
// camera will be able to read them, and the files to print.
class MarkerWindow : public QWidget {
    Q_OBJECT

public:
    explicit MarkerWindow(QWidget *parent = nullptr);
    ~MarkerWindow() override;

    // What the button does once a folder has been chosen.
    void save(const QString &folder);

private:
    void refresh();

    std::optional<patternfab::MarkerSheet> sheet_;
    QTemporaryDir *drawing_;

    QSpinBox *first_ = nullptr;
    QSpinBox *count_ = nullptr;
    QDoubleSpinBox *side_ = nullptr;
    QDoubleSpinBox *pictureMm_ = nullptr;
    QSpinBox *cameraWidth_ = nullptr;
    QSpinBox *dpi_ = nullptr;
    NoteLabel *note_ = nullptr;
    NoteLabel *saved_ = nullptr;
    QPushButton *save_ = nullptr;
    PreviewWidget *preview_ = nullptr;
};
