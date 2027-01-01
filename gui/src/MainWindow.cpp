#include "MainWindow.h"

#include <patternfab/MeasurementGoal.h>
#include <patternfab/NoiseFloorImage.h>
#include <patternfab/UncertaintyEngine.h>

#include "BoardWindow.h"
#include "Look.h"
#include "MarkerWindow.h"
#include "NextStep.h"
#include "NoiseFloorWidget.h"
#include "NoteLabel.h"
#include "PlanWindow.h"
#include "PreviewWidget.h"
#include "ReliefPreviewWidget.h"

#include <patternfab/ConstraintEngine.h>
#include <patternfab/Core.h>
#include <patternfab/DxfExport.h>
#include <patternfab/PngExport.h>
#include <patternfab/StlExport.h>
#include <patternfab/SvgExport.h>
#include <patternfab/VectorInput.h>

#include <QScreen>
#include <QAction>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QVBoxLayout>

#include <exception>
#include <stdexcept>

namespace {

QDoubleSpinBox *makeSpin(double min, double max, double step, int decimals, double value,
                         const QString &suffix) {
    auto *spin = new QDoubleSpinBox;
    spin->setRange(min, max);
    spin->setSingleStep(step);
    spin->setDecimals(decimals);
    spin->setValue(value);
    if (!suffix.isEmpty()) {
        spin->setSuffix(suffix);
    }
    return spin;
}

} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle(QString("PatternFab %1").arg(QString::fromStdString(patternfab::coreVersion())));
    setWindowIcon(QIcon(QStringLiteral(":/patternfab.png")));
    previewSvgPath_ = QDir(QDir::tempPath()).filePath("patternfab_preview.svg");
    previewStlPath_ = QDir(QDir::tempPath()).filePath("patternfab_preview.stl");
    buildActions();
    buildUi();
    setExportsEnabled(false);
    showWhereItStands();
    // No larger than the screen, less its own title bar and edges: squeezed by the system while it opens, a
    // window can show as stripes on a Mac.
    resize(QSize(1280, 820).boundedTo(screen()->availableSize() - QSize(16, 48)));
}

void MainWindow::buildActions() {
    const auto act = [this](const char *icon, const QString &name, auto what) {
        auto *action = new QAction(toolIcon(QString::fromLatin1(icon)), name, this);
        connect(action, &QAction::triggered, this, what);
        return action;
    };
    openAction_ = act("pqOpen", tr("&Open Pattern…"), &MainWindow::openPattern);
    openAction_->setShortcut(QKeySequence::Open);
    planAction_ = act("goal", tr("&Plan a Measurement…"), [this] {
        if (!plan_) {
            plan_ = new PlanWindow(this);
            connect(plan_, &PlanWindow::drawn, this, &MainWindow::loadPattern);
        }
        plan_->show();
        plan_->raise();
        plan_->activateWindow();
    });
    boardAction_ = act("board", tr("Make &Calibration Board…"), [this] {
        if (!board_) {
            board_ = new BoardWindow(this);
        }
        board_->show();
        board_->raise();
        board_->activateWindow();
    });
    markersAction_ = act("code-marker", tr("Make Code &Markers…"), [this] {
        if (!markers_) {
            markers_ = new MarkerWindow(this);
        }
        markers_->show();
        markers_->raise();
        markers_->activateWindow();
    });
    svgAction_ = act("stencil", tr("Export SVG, for a Stencil…"), &MainWindow::exportSvg);
    dxfAction_ = act("cut", tr("Export DXF, for a Laser Cutter…"), &MainWindow::exportDxf);
    pngAction_ = act("print", tr("Export PNG, for Printing…"), &MainWindow::exportPng);
    stlAction_ = act("stamp", tr("Export STL, for a Stamp or Mold…"), &MainWindow::exportStl);
    fitAction_ = act("pqResetCamera", tr("Whole Relief in View"), [this] {
        previewTabs_->setCurrentWidget(relief3d_);
        relief3d_->lookAtAll();
    });
    pictureAction_ = act("pqCaptureScreenshot", tr("Save Picture…"), [this] {
        QString path = QFileDialog::getSaveFileName(this, tr("Save Picture"), QString(), tr("Picture (*.png)"));
        if (path.isEmpty()) {
            return;
        }
        if (!path.endsWith(".png", Qt::CaseInsensitive)) {
            path += ".png";
        }
        if (savePicture(path)) {
            statusBar()->showMessage(tr("Saved %1").arg(QFileInfo(path).fileName()), 5000);
        } else {
            QMessageBox::critical(this, tr("Not saved"), tr("Could not write %1").arg(path));
        }
    });

    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(openAction_);
    fileMenu->addSeparator();
    fileMenu->addActions({svgAction_, dxfAction_, pngAction_, stlAction_});
    fileMenu->addSeparator();
    fileMenu->addAction(pictureAction_);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("&Quit"), QKeySequence::Quit, this, &QWidget::close);
    QMenu *makeMenu = menuBar()->addMenu(tr("&Make"));
    makeMenu->addActions({planAction_, boardAction_, markersAction_});
    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));
    viewMenu->addAction(fitAction_);

    // Icons alone; the name shows under the pointer, and stands in a menu.
    const auto bar = [this](const QString &name, const QList<QAction *> &actions) {
        QToolBar *tools = addToolBar(name);
        tools->setObjectName(name);
        tools->setIconSize(QSize(24, 24));
        tools->setToolButtonStyle(Qt::ToolButtonIconOnly);
        tools->addActions(actions);
    };
    bar(tr("Pattern"), {openAction_});
    bar(tr("Export"), {svgAction_, dxfAction_, pngAction_, stlAction_});
    bar(tr("Make"), {planAction_, boardAction_, markersAction_});
    bar(tr("Picture"), {fitAction_, pictureAction_});
    for (QAction *action : findChildren<QAction *>()) {
        if (!action->icon().isNull()) {
            QString name = action->text();
            action->setToolTip(name.remove('&').remove(QStringLiteral("…")));
        }
    }
}

void MainWindow::buildUi() {
    const auto formOf = [](QWidget *owner) {
        auto *form = new QFormLayout(owner);
        form->setContentsMargins(10, 8, 10, 8);
        form->setVerticalSpacing(6);
        form->setHorizontalSpacing(10);
        return form;
    };
    const auto readOnly = [] {
        auto *view = new QPlainTextEdit;
        view->setReadOnly(true);
        return view;
    };

    // --- Left, above: the pattern -------------------------------------
    auto *patternBox = new QGroupBox(tr("Pattern"));
    auto *patternForm = formOf(patternBox);
    fileLabel_ = new QLabel(tr("(none open)"));
    fileLabel_->setWordWrap(true);
    specimenLabel_ = new QLabel("-");
    resolutionLabel_ = new QLabel("-");
    speckleLabel_ = new QLabel("-");
    countLabel_ = new QLabel("-");
    patternForm->addRow(tr("File:"), fileLabel_);
    patternForm->addRow(tr("Specimen:"), specimenLabel_);
    patternForm->addRow(tr("Camera sees:"), resolutionLabel_);
    patternForm->addRow(tr("Speckle size:"), speckleLabel_);
    patternForm->addRow(tr("Speckles:"), countLabel_);

    // --- Left, below: can it be made, what can it measure -------------
    // Two tabs, because they answer different questions, and naming both on
    // screen is most of what tells a reader the second one exists at all.
    auto *makePage = new QWidget;
    auto *makeLayout = new QVBoxLayout(makePage);
    auto *limits = new QGroupBox(tr("Manufacturing limits"));
    auto *limitForm = formOf(limits);
    minFeatureSpin_ = makeSpin(0.0, 10.0, 0.01, 3, 0.15, tr(" mm"));
    bleedSpin_ = makeSpin(0.0, 5.0, 0.01, 3, 0.03, tr(" mm"));
    bridgeSpin_ = makeSpin(0.0, 10.0, 0.01, 3, 0.20, tr(" mm"));
    limitForm->addRow(tr("Smallest feature:"), minFeatureSpin_);
    limitForm->addRow(tr("Bleed compensation:"), bleedSpin_);
    limitForm->addRow(tr("Narrowest bridge:"), bridgeSpin_);
    makeLayout->addWidget(limits);
    auto *output = new QGroupBox(tr("Export settings"));
    auto *outputForm = formOf(output);
    dpiSpin_ = makeSpin(50.0, 4800.0, 50.0, 0, 600.0, tr(" dpi"));
    baseThicknessSpin_ = makeSpin(0.1, 50.0, 0.1, 2, 2.0, tr(" mm"));
    bumpHeightSpin_ = makeSpin(0.05, 20.0, 0.05, 2, 0.8, tr(" mm"));
    meshResSpin_ = makeSpin(1.0, 50.0, 1.0, 1, 8.0, tr(" /mm"));
    outputForm->addRow(tr("PNG resolution:"), dpiSpin_);
    outputForm->addRow(tr("Stamp base thickness:"), baseThicknessSpin_);
    outputForm->addRow(tr("Stamp bump height:"), bumpHeightSpin_);
    outputForm->addRow(tr("Stamp mesh resolution:"), meshResSpin_);
    makeLayout->addWidget(output);
    reportView_ = readOnly();
    reportView_->setMinimumHeight(110);
    makeLayout->addWidget(reportView_, 1);

    measurementView_ = readOnly();
    auto *seePage = new QWidget;
    auto *seeLayout = new QVBoxLayout(seePage);
    auto *with = new QGroupBox(tr("Measured with"));
    auto *withForm = formOf(with);
    patchSpin_ = new QSpinBox;
    patchSpin_->setRange(3, patternfab::kLargestSubsetRadiusPx);
    patchSpin_->setValue(patternfab::kSubsetRadiusPx);
    patchSpin_->setSuffix(tr(" px"));
    patchSpin_->setKeyboardTracking(false);
    patchSpin_->setToolTip(tr("The subset radius in SurView: how large a patch of the pattern is compared"));
    withForm->addRow(tr("Subset radius:"), patchSpin_);
    movementSpin_ = makeSpin(0.0, 100000.0, 0.5, 2, 0.0, tr(" µm"));
    movementSpin_->setSpecialValueText(tr("not said"));
    movementSpin_->setKeyboardTracking(false);
    withForm->addRow(tr("Smallest movement to see:"), movementSpin_);
    seeLayout->addWidget(with);
    seeLayout->addWidget(measurementView_, 1);
    connect(patchSpin_, &QSpinBox::valueChanged, this, &MainWindow::refreshMeasurement);
    connect(movementSpin_, &QDoubleSpinBox::valueChanged, this, &MainWindow::refreshMeasurement);
    sideTabs_ = new QTabWidget;
    sideTabs_->setTabPosition(QTabWidget::North);
    auto *scroll = new QScrollArea;
    scroll->setWidget(makePage);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    // It may scroll down on a short window, never sideways, where what is
    // hidden is easy to miss entirely.
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sideTabs_->addTab(scroll, tr("Can It Be Made"));
    sideTabs_->addTab(seePage, tr("What It Can Measure"));

    auto *left = new QWidget;
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(6, 6, 0, 6);
    leftLayout->addWidget(patternBox);
    leftLayout->addWidget(sideTabs_, 1);
    left->setMinimumWidth(340);

    // --- Right: the pictures ------------------------------------------
    preview_ = new PreviewWidget;
    relief3d_ = new ReliefPreviewWidget;
    previewTabs_ = new QTabWidget;
    previewTabs_->setDocumentMode(true);
    previewTabs_->addTab(preview_, tr("Pattern"));
    previewTabs_->addTab(relief3d_, tr("Stamp in 3D"));
    // ⚑ A tab of its own rather than an overlay on the pattern. The two answer
    // different questions -- what will be made, and what it will be able to
    // measure -- and a reader comparing a weak region against the speckle that
    // caused it switches between them, which is exactly what tabs are.
    noiseFloor_ = new NoiseFloorWidget;
    // ⚑ The caption goes ABOVE the picture, not below it. A word-wrapped label
    // under a widget that stretches is given one line and painted over, which
    // SurView's plot panel found the hard way -- and a note that is on screen
    // and unreadable is worse than one that is absent, because nothing says
    // there was anything to read. NoteLabel is the other half of that fix.
    auto *noiseTab = new QWidget;
    auto *noiseLayout = new QVBoxLayout(noiseTab);
    noiseLayout->setContentsMargins(0, 0, 0, 0);
    noiseLayout->setSpacing(0);
    noiseFloorNote_ = new NoteLabel;
    noiseFloorNote_->setContentsMargins(10, 8, 10, 8);
    noiseLayout->addWidget(noiseFloorNote_);
    noiseLayout->addWidget(noiseFloor_, 1);
    previewTabs_->addTab(noiseTab, tr("Noise Floor"));
    connect(previewTabs_, &QTabWidget::currentChanged, this, &MainWindow::onPreviewTabChanged);

    // Before there is a pattern, the four things one can begin with.
    auto *begin = new QWidget;
    begin->setObjectName(QStringLiteral("begin"));
    begin->setStyleSheet(QStringLiteral("QWidget#begin { background: %1; } QWidget#begin QLabel { color: #e8e9ea; }")
                             .arg(graphite.name()));
    auto *beginLayout = new QVBoxLayout(begin);
    auto *beginNote = new QLabel(tr("From a speckle pattern to a stamp, a stencil or a print."));
    auto *openButton = new QPushButton(tr("Open a Pattern"));
    openButton->setStyleSheet(primaryButtonStyle());
    connect(openButton, &QPushButton::clicked, openAction_, &QAction::trigger);
    auto *planButton = new QPushButton(planAction_->icon(), tr("Plan a Measurement"));
    connect(planButton, &QPushButton::clicked, planAction_, &QAction::trigger);
    auto *boardButton = new QPushButton(boardAction_->icon(), tr("Make a Calibration Board"));
    connect(boardButton, &QPushButton::clicked, boardAction_, &QAction::trigger);
    auto *markerButton = new QPushButton(markersAction_->icon(), tr("Make Code Markers"));
    connect(markerButton, &QPushButton::clicked, markersAction_, &QAction::trigger);
    beginLayout->addStretch(1);
    beginLayout->addWidget(beginNote, 0, Qt::AlignCenter);
    beginLayout->addSpacing(10);
    for (QPushButton *button : {openButton, planButton, boardButton, markerButton}) {
        beginLayout->addWidget(button, 0, Qt::AlignCenter);
        beginLayout->addSpacing(4);
    }
    beginLayout->addStretch(1);
    pages_ = new QStackedWidget;
    pages_->addWidget(begin);
    pages_->addWidget(previewTabs_);

    auto *split = new QSplitter;
    split->setHandleWidth(6);
    split->setChildrenCollapsible(false);
    split->addWidget(left);
    split->addWidget(pages_);
    split->setStretchFactor(1, 1);
    split->setSizes({370, 910});
    setCentralWidget(split);

    // The limits decide the report and every file; the rest only its own file.
    for (auto *spin : {minFeatureSpin_, bleedSpin_, bridgeSpin_}) {
        connect(spin, &QDoubleSpinBox::valueChanged, this, &MainWindow::refreshReport);
    }
    connect(bleedSpin_, &QDoubleSpinBox::valueChanged, this, [this] { settingChanged({}); });
    connect(dpiSpin_, &QDoubleSpinBox::valueChanged, this, [this] { settingChanged(QStringLiteral("png")); });
    // The relief is expensive to mesh: rebuilt only while its tab is showing.
    for (auto *spin : {baseThicknessSpin_, bumpHeightSpin_, meshResSpin_}) {
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this]() {
            relief3dDirty_ = true;
            if (previewTabs_->currentWidget() == relief3d_) {
                refreshReliefPreview();
            }
            settingChanged(QStringLiteral("stl"));
        });
    }

    nextStep_ = new QLabel;
    nextStep_->setObjectName(QStringLiteral("nextStep"));
    statusBar()->addPermanentWidget(nextStep_, 1);
}

void MainWindow::setExportsEnabled(bool enabled) {
    for (QAction *action : {svgAction_, dxfAction_, pngAction_, stlAction_, fitAction_, pictureAction_}) {
        action->setEnabled(enabled);
    }
}

void MainWindow::settingChanged(const QString &onlyFor) {
    if (stands_.exported.isEmpty()
        || (!onlyFor.isEmpty() && QFileInfo(stands_.exported).suffix().toLower() != onlyFor)) {
        return;
    }
    stands_.changedSinceExport = true;
    showWhereItStands();
}

void MainWindow::showWhereItStands() { nextStep_->setText(nextStep(stands_)); }

bool MainWindow::savePicture(const QString &path) { return previewTabs_->currentWidget()->grab().save(path, "PNG"); }

patternfab::ManufacturingConstraints MainWindow::currentConstraints() const {
    patternfab::ManufacturingConstraints c;
    c.minFeatureSizeMm = minFeatureSpin_->value();
    c.bleedCompensationMm = bleedSpin_->value();
    c.minBridgeWidthMm = bridgeSpin_->value();
    return c;
}

void MainWindow::openPattern() {
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open pattern"), QString(), tr("PatternFab pattern (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    loadPattern(path);
}

// Separated from the dialog so that a path can also arrive from the command
// line, which is how a file manager, a terminal and a screenshot script all
// open a pattern. The dialog is one caller of this, not the only door in.
void MainWindow::loadPattern(const QString &path) {
    try {
        patternfab::Pattern loaded = patternfab::loadPatternFromVectorFile(path.toStdString());
        pattern_ = std::move(loaded);
    } catch (const std::exception &e) {
        QMessageBox::critical(this, tr("Could not open pattern"), QString::fromUtf8(e.what()));
        return;
    }

    const auto &p = pattern_->params;
    fileLabel_->setText(QFileInfo(path).fileName());
    specimenLabel_->setText(tr("%1 × %2 mm").arg(p.specimenWidthMm).arg(p.specimenHeightMm));
    resolutionLabel_->setText(tr("%1 px/mm").arg(p.imagingResolutionPxPerMm));
    speckleLabel_->setText(tr("%1 mm").arg(p.targetSpeckleSizeMm));
    countLabel_->setText(QString::number(pattern_->primitives.size()));

    {
        // What it was drawn for, or what is usual.
        const QSignalBlocker patch(patchSpin_), movement(movementSpin_);
        patchSpin_->setValue(pattern_->goal ? pattern_->goal->subsetRadiusPx : patternfab::kSubsetRadiusPx);
        movementSpin_->setValue(pattern_->goal ? pattern_->goal->smallestMovementMm * 1000.0 : 0.0);
    }

    stands_ = {};
    stands_.patternOpen = true;
    setExportsEnabled(true);
    pages_->setCurrentWidget(previewTabs_);
    refreshReport();
    refreshPreview();
}

void MainWindow::refreshReport() {
    if (!pattern_) {
        return;
    }
    const patternfab::ConstraintReport report =
        patternfab::evaluateConstraints(*pattern_, currentConstraints());

    QString text;
    if (report.patternRequiresTiling) {
        text += tr("⚠ Requires tiling - periodicity risk. The pattern does not "
                   "cover the specimen in one application; repeating it injects "
                   "periodicity that aliases DIC correlation.\n\n");
    } else {
        text += tr("✓ Covers the specimen in a single application (no tiling "
                   "needed).\n\n");
    }

    text += tr("Minimum-feature violations: %1\n").arg(report.minimumFeatureSizeViolations.size());
    for (const auto &v : report.minimumFeatureSizeViolations) {
        text += tr("  • #%1: %2\n").arg(v.primitiveIndex).arg(QString::fromStdString(v.message));
    }
    text += tr("\nBridging violations: %1\n").arg(report.bridgingViolations.size());
    for (const auto &v : report.bridgingViolations) {
        text += tr("  • #%1-#%2: %3\n")
                    .arg(v.primitiveIndexA)
                    .arg(v.primitiveIndexB)
                    .arg(QString::fromStdString(v.message));
    }
    reportView_->setPlainText(text);
    stands_.needsTiling = report.patternRequiresTiling;
    stands_.cannotBeMade =
        static_cast<int>(report.minimumFeatureSizeViolations.size() + report.bridgingViolations.size());
    showWhereItStands();
    refreshMeasurement();
}

void MainWindow::refreshMeasurement() {
    if (!pattern_) {
        return;
    }

    // ⚑ The wording is core's, not composed here. Both figures need
    // qualifications to be read correctly -- the subset radius, that the floor
    // is a bound, and which direction is better -- and a widget is where such
    // sentences quietly rot. core/UncertaintyEngine.h owns them and tests them.
    patternfab::SensorNoiseProfile noise;
    noise.S = 1.2e-4;
    noise.O = 4.0e-6;
    patternfab::ImagingConditions conditions;
    if (pattern_->goal) {
        noise = {pattern_->goal->noiseS, pattern_->goal->noiseO};
        conditions = pattern_->goal->conditions;
    }
    const double neededPx =
        movementSpin_->value() / 1000.0 * pattern_->params.imagingResolutionPxPerMm / patternfab::kTimesTheNoise;

    QString text;
    try {
        const patternfab::NoiseFloorMap floorMap =
            patternfab::computeNoiseFloorMap(*pattern_, noise, patchSpin_->value(), conditions);
        const patternfab::NoiseFloorSummary summary = patternfab::summariseNoiseFloor(floorMap);
        if (neededPx > 0.0) {
            const double share = 100.0 * patternfab::shareWithin(floorMap, neededPx);
            text += share >= 95.0
                        ? tr("✓ It sees movements from %1 µm at %2% of the points.\n\n").arg(movementSpin_->value()).arg(share, 0, 'f', 0)
                        : tr("⚠ It sees movements from %1 µm at only %2% of the points. A larger subset radius helps, or finer "
                             "and closer speckles. The Noise Floor picture shows where.\n\n")
                              .arg(movementSpin_->value())
                              .arg(share, 0, 'f', 0);
        }
        text += QString::fromStdString(patternfab::describeNoiseFloor(floorMap, summary));

        // The same figures as a picture, from the same map -- computed once and
        // handed to both, so the panel and the picture cannot come to disagree
        // about the same pattern.
        const patternfab::NoiseFloorScale scale = patternfab::scaleNoiseFloor(summary, neededPx);
        noiseFloor_->showMap(floorMap, scale);
        noiseFloorNote_->setText(QString::fromStdString(
            patternfab::noiseFloorScaleCaption(floorMap.subsetRadiusPx, scale)));

        const patternfab::UncertaintyMap confidence =
            patternfab::computeUncertaintyMap(*pattern_, noise);
        const double flat = patternfab::lowConfidenceFraction(confidence, 1.0);
        // ⚑ Named for what it is, because the obvious reading is wrong: most
        // pixels of ANY speckle pattern are flat, inside a dot or in the
        // background, and correlation works over subsets rather than single
        // pixels. A high share here is expected and is not a failing grade.
        text += tr("\nPer-pixel confidence (gradient over sensor noise; higher "
                   "is better, the other way round from the figure above): %1% "
                   "of pixels carry no gradient, which is normal for any "
                   "speckle and is not a fault.\n")
                    .arg(flat * 100.0, 0, 'f', 1);
    } catch (const std::exception &e) {
        text = tr("Unavailable: %1\n").arg(QString::fromLatin1(e.what()));
        noiseFloor_->clear();
        noiseFloorNote_->setText(tr("Unavailable: %1").arg(QString::fromLatin1(e.what())));
    }

    measurementView_->setPlainText(text);
}

void MainWindow::refreshPreview() {
    if (!pattern_) {
        preview_->clear();
        relief3d_->clear();
        return;
    }
    // Preview the raw design geometry (bleed compensation is a sub-visible
    // fabrication offset applied at export time, not a design change).
    try {
        patternfab::exportPatternToSvg(*pattern_, previewSvgPath_.toStdString());
        preview_->showSvg(previewSvgPath_);
    } catch (const std::exception &e) {
        preview_->clear();
        statusBar()->showMessage(tr("Preview failed: %1").arg(QString::fromUtf8(e.what())), 5000);
    }

    // The 3D relief is comparatively expensive to mesh; rebuild it now only if
    // its tab is showing, otherwise defer until the user switches to it.
    relief3dDirty_ = true;
    if (previewTabs_->currentWidget() == relief3d_) {
        refreshReliefPreview();
    }
}

void MainWindow::refreshReliefPreview() {
    if (!pattern_) {
        relief3d_->clear();
        return;
    }
    try {
        patternfab::exportPatternToStl(*pattern_, previewStlPath_.toStdString(), currentRelief());
        relief3d_->showStl(previewStlPath_);
        relief3dDirty_ = false;
    } catch (const std::exception &e) {
        relief3d_->clear();
        statusBar()->showMessage(tr("3D preview failed: %1").arg(QString::fromUtf8(e.what())), 5000);
    }
}

void MainWindow::onPreviewTabChanged() {
    if (pattern_ && relief3dDirty_ && previewTabs_->currentWidget() == relief3d_) {
        refreshReliefPreview();
    }
}

patternfab::ReliefParameters MainWindow::currentRelief() const {
    patternfab::ReliefParameters relief;
    relief.baseThicknessMm = baseThicknessSpin_->value();
    relief.bumpHeightMm = bumpHeightSpin_->value();
    relief.meshResolutionPerMm = meshResSpin_->value();
    return relief;
}

patternfab::Pattern MainWindow::fabricationGeometry() const {
    return patternfab::applyBleedCompensation(*pattern_, currentConstraints());
}

void MainWindow::exportTo(const QString &path) {
    const patternfab::Pattern geo = fabricationGeometry();
    const std::string to = path.toStdString();
    const QString kind = QFileInfo(path).suffix().toLower();
    if (kind == "svg") {
        patternfab::exportPatternToSvg(geo, to);
    } else if (kind == "dxf") {
        patternfab::exportPatternToDxf(geo, to);
    } else if (kind == "png") {
        patternfab::exportPatternToPng(geo, to, dpiSpin_->value());
    } else if (kind == "stl") {
        patternfab::exportPatternToStl(geo, to, currentRelief());
    } else {
        throw std::invalid_argument("PatternFab writes .svg, .dxf, .png and .stl.");
    }
    stands_.exported = QFileInfo(path).fileName();
    stands_.changedSinceExport = false;
    showWhereItStands();
}

void MainWindow::askAndExport(const QString &title, const QString &kind) {
    if (!pattern_) {
        return;
    }
    QString path =
        QFileDialog::getSaveFileName(this, title, QString(), QString("%1 (*.%2)").arg(kind.toUpper(), kind));
    if (path.isEmpty()) {
        return;
    }
    if (!path.endsWith('.' + kind, Qt::CaseInsensitive)) {
        path += '.' + kind;
    }
    try {
        exportTo(path);
    } catch (const std::exception &e) {
        QMessageBox::critical(this, tr("Export failed"), QString::fromUtf8(e.what()));
    }
}

void MainWindow::exportSvg() { askAndExport(tr("Export SVG"), "svg"); }
void MainWindow::exportDxf() { askAndExport(tr("Export DXF"), "dxf"); }
void MainWindow::exportPng() { askAndExport(tr("Export PNG"), "png"); }
void MainWindow::exportStl() { askAndExport(tr("Export STL"), "stl"); }
