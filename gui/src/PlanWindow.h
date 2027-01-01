#pragma once

#include <patternfab/MeasurementGoal.h>

#include <QWidget>

#include <optional>

class NoteLabel;
class PreviewWidget;
class QDoubleSpinBox;
class QPushButton;
class QSpinBox;
class QTemporaryDir;

// Make > Plan a Measurement: how small a movement somebody needs to see, and the
// speckles and patch that see it. The pattern can then be drawn and saved, its goal with
// it, and SurView opens the same file.
class PlanWindow : public QWidget {
    Q_OBJECT

public:
    explicit PlanWindow(QWidget *parent = nullptr);
    ~PlanWindow() override;

    // What the button does once a name has been chosen. False if it could not be written.
    bool save(const QString &path);

signals:
    void drawn(const QString &path);

private:
    void refresh();

    std::optional<patternfab::MeasurementPlan> plan_;
    QTemporaryDir *drawing_;

    QDoubleSpinBox *width_ = nullptr;
    QDoubleSpinBox *height_ = nullptr;
    QSpinBox *pixels_ = nullptr;
    QDoubleSpinBox *movement_ = nullptr;
    QDoubleSpinBox *speckle_ = nullptr;
    QDoubleSpinBox *gap_ = nullptr;
    QSpinBox *contrast_ = nullptr;
    NoteLabel *note_ = nullptr;
    NoteLabel *saved_ = nullptr;
    NoteLabel *sampleNote_ = nullptr;
    QPushButton *save_ = nullptr;
    PreviewWidget *preview_ = nullptr;
};
