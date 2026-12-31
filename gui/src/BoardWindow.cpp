#include "BoardWindow.h"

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

BoardWindow::BoardWindow(QWidget *parent) : QWidget(parent, Qt::Window), drawing_(new QTemporaryDir) {
    setWindowTitle(tr("Make Calibration Board"));
    resize(980, 620);

    auto *root = new QHBoxLayout(this);
    auto *column = new QVBoxLayout;
    root->addLayout(column, 2);

    auto *what = new NoteLabel;
    what->setText(tr("Dots at known places, for calibrating the two cameras of a stereo set-up. Choose it so that it "
                     "fills about half the picture where the specimen will be: large enough to be read well, and "
                     "with room to tilt it and move it into every corner."));
    column->addWidget(what);

    auto *form = new QFormLayout;
    const auto whole = [&](const QString &label, int least, int most, int value, const QString &unit) {
        auto *spin = new QSpinBox;
        spin->setRange(least, most);
        spin->setValue(value);
        spin->setSuffix(unit);
        form->addRow(label, spin);
        connect(spin, &QSpinBox::valueChanged, this, &BoardWindow::refresh);
        return spin;
    };
    columns_ = whole(tr("Columns of dots:"), 2, 99, 12, {});
    rows_ = whole(tr("Rows of dots, fewer than columns:"), 2, 99, 9, {});
    spacing_ = new QDoubleSpinBox;
    spacing_->setRange(0.1, 1000.0);
    spacing_->setDecimals(2);
    spacing_->setValue(10.0);
    spacing_->setSuffix(tr(" mm"));
    form->addRow(tr("From dot to dot:"), spacing_);
    connect(spacing_, &QDoubleSpinBox::valueChanged, this, &BoardWindow::refresh);
    cameraWidth_ = whole(tr("Your camera's picture is wide:"), 100, 100000, 2448, tr(" px"));
    dpi_ = whole(tr("Resolution of the PNG:"), 50, 4800, 1200, tr(" dpi"));
    column->addLayout(form);

    note_ = new NoteLabel;
    column->addWidget(note_);

    save_ = new QPushButton(tr("Save board and its file…"));
    save_->setStyleSheet(primaryButtonStyle());
    connect(save_, &QPushButton::clicked, this, [this] {
        const QString folder = QFileDialog::getExistingDirectory(this, tr("Folder for the board"));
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

BoardWindow::~BoardWindow() { delete drawing_; }

void BoardWindow::refresh() {
    saved_->clear();
    try {
        board_ = patternfab::designBoard(columns_->value(), rows_->value(), spacing_->value());
        note_->setText(tr("Board %1. ").arg(QString::fromStdString(patternfab::boardId(*board_)))
                       + QString::fromStdString(patternfab::describeBoard(*board_, cameraWidth_->value())));
        const QString path = drawing_->filePath(QStringLiteral("board.svg"));
        patternfab::exportPatternToSvg(patternfab::boardPattern(*board_), path.toStdString());
        preview_->showSvg(path);
    } catch (const std::exception &e) {
        board_.reset();
        note_->setText(QString::fromUtf8(e.what()));
        preview_->clear();
    }
    save_->setEnabled(board_.has_value());
}

void BoardWindow::save(const QString &folder) {
    if (!board_) {
        return;
    }
    try {
        const QString stem =
            QString::fromStdString(patternfab::writeBoard(*board_, folder.toStdString(), dpi_->value()));
        saved_->setText(tr("Saved as %1, with .svg, .dxf and .png to make it from. Keep the .json: it is what "
                           "SurView opens to know this board.").arg(QDir::toNativeSeparators(stem)));
    } catch (const std::exception &e) {
        saved_->setText(tr("Not saved: %1").arg(QString::fromUtf8(e.what())));
    }
}
