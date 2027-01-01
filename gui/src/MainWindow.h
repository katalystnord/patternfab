#pragma once

#include <patternfab/ConstraintEngine.h>
#include <patternfab/Pattern.h>
#include <patternfab/StlExport.h>

#include "NextStep.h"

#include <QMainWindow>

#include <optional>
#include <string>

class BoardWindow;
class MarkerWindow;
class NoiseFloorWidget;
class NoteLabel;
class PlanWindow;
class PreviewWidget;
class ReliefPreviewWidget;
class QAction;
class QDoubleSpinBox;
class QLabel;
class QPlainTextEdit;
class QSpinBox;
class QStackedWidget;
class QTabWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    // Load a pattern from a path, reporting any failure in a dialog. Public
    // because main() calls it for a path given on the command line.
    void loadPattern(const QString &path);
    // Writes the pattern in the format the file's name asks for (.svg, .dxf, .png,
    // .stl), bleed compensated. Throws in words when it cannot.
    void exportTo(const QString &path);
    // The picture that is on screen, as a PNG.
    bool savePicture(const QString &path);

private slots:
    void openPattern();
    void exportSvg();
    void exportDxf();
    void exportPng();
    void exportStl();

private:
    void buildActions();
    void buildUi();
    void showWhereItStands();
    // A setting that decides an exported file was changed. `onlyFor`: the one
    // format it matters to, empty for all.
    void settingChanged(const QString &onlyFor);
    // Recompute + display the constraint report for the loaded pattern under
    // the current manufacturing constraints. Called on load and whenever a
    // constraint spin box changes.
    void refreshReport();

    // What the pattern can MEASURE, as opposed to whether it can be made.
    // Its own panel rather than more text in the constraint report: they
    // answer different questions, and a reader after one should not have to
    // scroll past the other to reach it.
    void refreshMeasurement();
    // Regenerate the 2D preview SVG (raw design geometry) and hand it to the
    // view; marks the 3D relief preview stale (rebuilt lazily when shown).
    void refreshPreview();
    // Rebuild the 3D relief preview STL from the current relief parameters.
    // Meshing is non-trivial, so this runs only when the 3D tab is actually
    // visible (or on demand), guarded by relief3dDirty_.
    void refreshReliefPreview();
    void onPreviewTabChanged();
    void setExportsEnabled(bool enabled);

    patternfab::ManufacturingConstraints currentConstraints() const;
    patternfab::ReliefParameters currentRelief() const;
    // Bleed-compensated fabrication geometry for export. May throw (e.g. a
    // polygon under nonzero bleed, which core refuses rather than approximate).
    patternfab::Pattern fabricationGeometry() const;
    // Asks for a path and exports to it, saying so if it fails.
    void askAndExport(const QString &title, const QString &kind);

    std::optional<patternfab::Pattern> pattern_;
    QString previewSvgPath_;
    QString previewStlPath_;
    bool relief3dDirty_ = true;

    BoardWindow *board_ = nullptr;
    MarkerWindow *markers_ = nullptr;
    PlanWindow *plan_ = nullptr;
    QTabWidget *previewTabs_ = nullptr;
    PreviewWidget *preview_ = nullptr;
    ReliefPreviewWidget *relief3d_ = nullptr;
    NoiseFloorWidget *noiseFloor_ = nullptr;
    NoteLabel *noiseFloorNote_ = nullptr;

    QLabel *fileLabel_ = nullptr;
    QLabel *specimenLabel_ = nullptr;
    QLabel *resolutionLabel_ = nullptr;
    QLabel *speckleLabel_ = nullptr;
    QLabel *countLabel_ = nullptr;

    QDoubleSpinBox *minFeatureSpin_ = nullptr;
    QDoubleSpinBox *bleedSpin_ = nullptr;
    QDoubleSpinBox *bridgeSpin_ = nullptr;

    QPlainTextEdit *reportView_ = nullptr;
    QPlainTextEdit *measurementView_ = nullptr;
    QSpinBox *patchSpin_ = nullptr;
    QDoubleSpinBox *movementSpin_ = nullptr;

    QDoubleSpinBox *dpiSpin_ = nullptr;
    QDoubleSpinBox *baseThicknessSpin_ = nullptr;
    QDoubleSpinBox *bumpHeightSpin_ = nullptr;
    QDoubleSpinBox *meshResSpin_ = nullptr;

    QStackedWidget *pages_ = nullptr;
    QTabWidget *sideTabs_ = nullptr;
    QLabel *nextStep_ = nullptr;
    WorkStands stands_;

    QAction *openAction_ = nullptr;
    QAction *boardAction_ = nullptr;
    QAction *markersAction_ = nullptr;
    QAction *planAction_ = nullptr;
    QAction *svgAction_ = nullptr;
    QAction *dxfAction_ = nullptr;
    QAction *pngAction_ = nullptr;
    QAction *stlAction_ = nullptr;
    QAction *fitAction_ = nullptr;
    QAction *pictureAction_ = nullptr;
};
