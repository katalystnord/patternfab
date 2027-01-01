#include "PlanWindow.h"

#include "Look.h"
#include "NoteLabel.h"
#include "PreviewWidget.h"

#include <patternfab/SvgExport.h>
#include <patternfab/VectorInput.h>

#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QVBoxLayout>

#include <algorithm>
#include <exception>

PlanWindow::PlanWindow(QWidget *parent) : QWidget(parent, Qt::Window), drawing_(new QTemporaryDir) {
    setWindowTitle(tr("Plan a Measurement"));
    resize(980, 640);

    auto *root = new QHBoxLayout(this);
    auto *column = new QVBoxLayout;
    root->addLayout(column, 2);

    auto *what = new NoteLabel;
    what->setText(tr("Say how small a movement you need to see. PatternFab works out how large the speckles have to be, and "
                     "how large a patch of them SurView has to compare."));
    column->addWidget(what);

    auto *form = new QFormLayout;
    const auto length = [&](const QString &label, double least, double most, int decimals, double value, const QString &unit) {
        auto *spin = new QDoubleSpinBox;
        spin->setRange(least, most);
        spin->setDecimals(decimals);
        spin->setValue(value);
        spin->setSuffix(unit);
        spin->setKeyboardTracking(false);
        form->addRow(label, spin);
        connect(spin, &QDoubleSpinBox::valueChanged, this, &PlanWindow::refresh);
        return spin;
    };
    const auto whole = [&](const QString &label, int least, int most, int value, const QString &unit) {
        auto *spin = new QSpinBox;
        spin->setRange(least, most);
        spin->setValue(value);
        spin->setSuffix(unit);
        spin->setKeyboardTracking(false);
        form->addRow(label, spin);
        connect(spin, &QSpinBox::valueChanged, this, &PlanWindow::refresh);
        return spin;
    };
    movement_ = length(tr("Smallest movement to see:"), 0.01, 100000.0, 2, 5.0, tr(" µm"));
    width_ = length(tr("Specimen, width:"), 0.1, 10000.0, 1, 100.0, tr(" mm"));
    height_ = length(tr("Specimen, height:"), 0.1, 10000.0, 1, 25.0, tr(" mm"));
    pixels_ = whole(tr("Its width in the picture:"), 10, 100000, 2000, tr(" px"));
    speckle_ = length(tr("Smallest speckle you can make:"), 0.0, 100.0, 2, 0.15, tr(" mm"));
    gap_ = length(tr("Smallest gap you can make:"), 0.0, 100.0, 2, 0.05, tr(" mm"));
    contrast_ = whole(tr("Contrast in the picture:"), 5, 100, 60, tr("%"));
    contrast_->setToolTip(tr("How far apart black and white come out, of all the grays the camera has. Some 60% is a well "
                             "lit specimen."));
    column->addLayout(form);

    note_ = new NoteLabel;
    column->addWidget(note_);

    save_ = new QPushButton(tr("Draw and Save This Pattern…"));
    save_->setStyleSheet(primaryButtonStyle());
    connect(save_, &QPushButton::clicked, this, [this] {
        QString path = QFileDialog::getSaveFileName(this, tr("Save the pattern"), QStringLiteral("pattern.json"),
                                                    tr("PatternFab pattern (*.json)"));
        if (path.isEmpty()) {
            return;
        }
        if (!path.endsWith(".json", Qt::CaseInsensitive)) {
            path += ".json";
        }
        save(path);
    });
    column->addWidget(save_, 0, Qt::AlignLeft);
    saved_ = new NoteLabel;
    column->addWidget(saved_);
    column->addStretch(1);

    auto *pictures = new QVBoxLayout;
    root->addLayout(pictures, 3);
    sampleNote_ = new NoteLabel;
    pictures->addWidget(sampleNote_);
    preview_ = new PreviewWidget;
    pictures->addWidget(preview_, 1);
    refresh();
}

PlanWindow::~PlanWindow() { delete drawing_; }

void PlanWindow::refresh() {
    saved_->clear();
    sampleNote_->clear();
    plan_.reset();
    try {
        patternfab::MeasurementRequest request;
        request.specimenWidthMm = width_->value();
        request.specimenHeightMm = height_->value();
        request.pixelsAcross = pixels_->value();
        request.smallestMovementMm = movement_->value() / 1000.0;
        request.minFeatureSizeMm = speckle_->value();
        request.minGapMm = gap_->value();
        request.conditions.contrast = contrast_->value() / 100.0;
        plan_ = patternfab::planMeasurement(request);
        note_->setText(QString::fromStdString(patternfab::describePlan(*plan_)));

        // A corner of it, near enough to see single speckles.
        patternfab::MeasurementPlan corner = *plan_;
        const double side = 5.0 * corner.patchMm();
        corner.request.specimenWidthMm = std::min(corner.request.specimenWidthMm, side);
        corner.request.specimenHeightMm = std::min(corner.request.specimenHeightMm, side);
        const QString path = drawing_->filePath(QStringLiteral("corner.svg"));
        patternfab::exportPatternToSvg(patternfab::drawPlannedPattern(corner), path.toStdString());
        preview_->showSvg(path);
        sampleNote_->setText(tr("How it will look, %1 × %2 mm of it. A patch is a fifth of the picture's longer side.")
                                 .arg(corner.request.specimenWidthMm, 0, 'g', 3)
                                 .arg(corner.request.specimenHeightMm, 0, 'g', 3));
    } catch (const std::exception &e) {
        plan_.reset();
        note_->setText(QString::fromUtf8(e.what()));
        preview_->clear();
    }
    save_->setEnabled(plan_.has_value());
}

bool PlanWindow::save(const QString &path) {
    if (!plan_) {
        return false;
    }
    try {
        patternfab::savePatternToVectorFile(patternfab::drawPlannedPattern(*plan_), path.toStdString());
    } catch (const std::exception &e) {
        saved_->setText(tr("Not saved: %1").arg(QString::fromUtf8(e.what())));
        return false;
    }
    saved_->setText(tr("Saved, and open in PatternFab's window, where you export it for making. Keep the file: SurView opens "
                       "it too, and measures with the same patch."));
    emit drawn(path);
    return true;
}
