#include "MarkerWindow.h"

#include "Look.h"

#include "NoteLabel.h"
#include "PreviewWidget.h"

#include <patternfab/SvgExport.h>

#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QVBoxLayout>

#include <exception>

MarkerWindow::MarkerWindow(QWidget *parent) : QWidget(parent, Qt::Window), drawing_(new QTemporaryDir) {
    setWindowTitle(tr("Make Code Markers"));
    resize(980, 620);

    auto *root = new QHBoxLayout(this);
    auto *column = new QVBoxLayout;
    root->addLayout(column, 2);

    auto *what = new NoteLabel;
    what->setText(tr("Numbered squares to stand beside a specimen. SurView finds them again after the camera has been "
                     "taken down and set up anew, where the bench itself has no pattern to go by. One on the specimen "
                     "tells which specimen a photograph shows."));
    column->addWidget(what);

    auto *form = new QFormLayout;
    const auto whole = [&](const QString &label, int least, int most, int value, const QString &unit) {
        auto *spin = new QSpinBox;
        spin->setRange(least, most);
        spin->setValue(value);
        spin->setSuffix(unit);
        form->addRow(label, spin);
        connect(spin, &QSpinBox::valueChanged, this, &MarkerWindow::refresh);
        return spin;
    };
    const auto length = [&](const QString &label, double value) {
        auto *spin = new QDoubleSpinBox;
        spin->setRange(0.1, 100000.0);
        spin->setDecimals(1);
        spin->setValue(value);
        spin->setSuffix(tr(" mm"));
        form->addRow(label, spin);
        connect(spin, &QDoubleSpinBox::valueChanged, this, &MarkerWindow::refresh);
        return spin;
    };
    first_ = whole(tr("First number:"), 0, 249, 0, {});
    count_ = whole(tr("How many:"), 1, 250, 6, {});
    side_ = length(tr("Black square:"), 20.0);
    pictureMm_ = length(tr("Your camera's picture shows, across:"), 300.0);
    cameraWidth_ = whole(tr("Your camera's picture is wide:"), 100, 100000, 2448, tr(" px"));
    dpi_ = whole(tr("Resolution of the PNG:"), 50, 4800, 600, tr(" dpi"));
    column->addLayout(form);

    note_ = new NoteLabel;
    column->addWidget(note_);

    save_ = new QPushButton(tr("Save markers…"));
    save_->setStyleSheet(primaryButtonStyle());
    connect(save_, &QPushButton::clicked, this, [this] {
        const QString folder = QFileDialog::getExistingDirectory(this, tr("Folder for the markers"));
        if (!folder.isEmpty()) {
            save(folder);
        }
    });
    column->addWidget(save_, 0, Qt::AlignLeft);
    saved_ = new NoteLabel;
    column->addWidget(saved_);
    column->addStretch(1);

    preview_ = new PreviewWidget;
    root->addWidget(preview_, 3);
    refresh();
}

MarkerWindow::~MarkerWindow() { delete drawing_; }

void MarkerWindow::refresh() {
    saved_->clear();
    try {
        sheet_ = patternfab::designMarkerSheet(first_->value(), count_->value(), side_->value());
        note_->setText(QString::fromStdString(
            patternfab::describeMarkerSheet(*sheet_, pictureMm_->value(), cameraWidth_->value())));
        const QString path = drawing_->filePath(QStringLiteral("markers.svg"));
        patternfab::exportPatternToSvg(patternfab::markerSheetPattern(*sheet_), path.toStdString());
        preview_->showSvg(path);
    } catch (const std::exception &e) {
        sheet_.reset();
        note_->setText(QString::fromUtf8(e.what()));
        preview_->clear();
    }
    save_->setEnabled(sheet_.has_value());
}

void MarkerWindow::save(const QString &folder) {
    if (!sheet_) {
        return;
    }
    try {
        const QString stem =
            QString::fromStdString(patternfab::writeMarkerSheet(*sheet_, folder.toStdString(), dpi_->value()));
        saved_->setText(tr("Saved as %1, with .svg, .dxf and .png to print from.").arg(QDir::toNativeSeparators(stem)));
    } catch (const std::exception &e) {
        saved_->setText(tr("Not saved: %1").arg(QString::fromUtf8(e.what())));
    }
}
