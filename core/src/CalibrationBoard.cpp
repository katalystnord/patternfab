#include "patternfab/CalibrationBoard.h"

#include "Lettering.h"

#include "patternfab/DxfExport.h"
#include "patternfab/PngExport.h"
#include "patternfab/SvgExport.h"

#include <nlohmann/json.hpp>

#include <QByteArray>
#include <QCryptographicHash>

#include <cmath>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <filesystem>
#include <stdexcept>

namespace patternfab {

namespace {

bool same(const BoardCell &a, const BoardCell &b) { return a.column == b.column && a.row == b.row; }

} // namespace

CalibrationBoard designBoard(int columns, int rows, double spacingMm) {
    if (!(spacingMm > 0.0) || !std::isfinite(spacingMm)) {
        throw std::runtime_error("The spacing between dots must be more than 0 mm.");
    }
    if (columns <= rows) {
        throw std::runtime_error("A board needs more columns than rows: that is how its two directions are told apart.");
    }
    if (rows < 5) { // and so at least 6 columns
        throw std::runtime_error("A board needs at least 5 rows, or there is no room for its three rings.");
    }
    CalibrationBoard board;
    board.columns = columns;
    board.rows = rows;
    board.spacingMm = spacingMm;
    // Half dot, half gap. The hole is half the dot, so that the ring's wall and
    // the light around it are both wide enough to survive a tilted view.
    board.dotDiameterMm = 0.5 * spacingMm;
    board.ringHoleDiameterMm = 0.25 * spacingMm;
    // One dot in from the edge, so a ring is not the first thing lost when the
    // board runs out of the picture, and otherwise as far apart as they can be.
    board.originRing = {1, 1};
    board.xRing = {columns - 2, 1};
    board.yRing = {1, rows - 2};
    board.firstDotXMm = spacingMm;
    board.firstDotYMm = spacingMm;
    board.widthMm = board.firstDotXMm + board.checkLengthXMm() + 1.7 * spacingMm;
    board.heightMm = board.firstDotYMm + board.checkLengthYMm() + 2.2 * spacingMm;
    return board;
}

std::string boardId(const CalibrationBoard &board) {
    const auto whole = [](int value) { return std::to_string(value); };
    const std::string text =
        "calibration-board-1;" + whole(board.columns) + ";" + whole(board.rows) + ";" + sixDecimals(board.spacingMm) + ";" +
        sixDecimals(board.dotDiameterMm) + ";" + sixDecimals(board.ringHoleDiameterMm) + ";" +
        whole(board.originRing.column) + "," + whole(board.originRing.row) + ";" + whole(board.xRing.column) + "," +
        whole(board.xRing.row) + ";" + whole(board.yRing.column) + "," + whole(board.yRing.row) + ";" +
        sixDecimals(board.firstDotXMm) + "," + sixDecimals(board.firstDotYMm) + ";" + sixDecimals(board.widthMm) + "," +
        sixDecimals(board.heightMm);
    const QByteArray hash = QCryptographicHash::hash(QByteArray::fromStdString(text), QCryptographicHash::Sha256);
    return hash.toHex().left(8).toUpper().toStdString();
}

Pattern boardPattern(const CalibrationBoard &board) {
    const double s = board.spacingMm;
    Pattern pattern;
    pattern.params.specimenWidthMm = board.widthMm;
    pattern.params.specimenHeightMm = board.heightMm;
    pattern.params.targetSpeckleSizeMm = board.dotDiameterMm;
    std::vector<Primitive> &out = pattern.primitives;

    for (int row = 0; row < board.rows; ++row) {
        for (int column = 0; column < board.columns; ++column) {
            const BoardCell cell{column, row};
            Primitive dot;
            dot.centerXMm = board.firstDotXMm + column * s;
            dot.centerYMm = board.firstDotYMm + row * s;
            dot.radiusXMm = dot.radiusYMm = board.dotDiameterMm / 2.0;
            if (same(cell, board.originRing) || same(cell, board.xRing) || same(cell, board.yRing)) {
                dot.holeRadiusMm = board.ringHoleDiameterMm / 2.0;
            }
            out.push_back(dot);
        }
    }

    const double lastX = board.firstDotXMm + board.checkLengthXMm();
    const double lastY = board.firstDotYMm + board.checkLengthYMm();
    const double below = lastY + s;
    const double beside = lastX + s;
    out.push_back(box(board.firstDotXMm, below, 0.1 * s, 0.4 * s));
    out.push_back(box(lastX, below, 0.1 * s, 0.4 * s));
    out.push_back(box(beside, board.firstDotYMm, 0.4 * s, 0.1 * s));
    out.push_back(box(beside, lastY, 0.4 * s, 0.1 * s));

    const double height = 0.3 * s;
    const double middleX = (board.firstDotXMm + lastX) / 2.0;
    Lettering upright(out, height, false);
    upright.write(plain(board.checkLengthXMm()) + " mm", middleX, below);
    upright.write("Id " + boardId(board), middleX, below + 0.65 * s);
    Lettering turned(out, height, true);
    turned.write(plain(board.checkLengthYMm()) + " mm", beside, (board.firstDotYMm + lastY) / 2.0);
    return pattern;
}

std::string boardFile(const CalibrationBoard &board) {
    const auto cell = [](const BoardCell &c) { return nlohmann::ordered_json{c.column, c.row}; };
    nlohmann::ordered_json file;
    file["format"] = "calibration-board";
    file["format_version"] = 1;
    file["id"] = boardId(board);
    file["columns"] = board.columns;
    file["rows"] = board.rows;
    file["spacing_mm"] = board.spacingMm;
    file["dot_diameter_mm"] = board.dotDiameterMm;
    file["ring_hole_diameter_mm"] = board.ringHoleDiameterMm;
    file["origin_ring"] = cell(board.originRing);
    file["x_ring"] = cell(board.xRing);
    file["y_ring"] = cell(board.yRing);
    file["first_dot_mm"] = {board.firstDotXMm, board.firstDotYMm};
    file["board_size_mm"] = {board.widthMm, board.heightMm};
    file["check_lengths_mm"] = {board.checkLengthXMm(), board.checkLengthYMm()};
    file["producer"] = "PatternFab";
    return file.dump(2) + "\n";
}

double flatnessNeededMm(const CalibrationBoard &board, int imageWidthPx) {
    return imageWidthPx > 0 ? 0.1 * board.widthMm / imageWidthPx : 0.0;
}

std::string writeBoard(const CalibrationBoard &board, const std::string &folder, double dpi) {
    namespace fs = std::filesystem;
    std::error_code failed;
    fs::create_directories(folder, failed);
    if (failed) {
        throw std::runtime_error("could not make the folder " + folder + ": " + failed.message());
    }
    const std::string stem = (fs::path(folder) / ("board-" + boardId(board))).string();
    const Pattern pattern = boardPattern(board);
    exportPatternToSvg(pattern, stem + ".svg");
    exportPatternToDxf(pattern, stem + ".dxf");
    exportPatternToPng(pattern, stem + ".png", dpi);
    std::ofstream file(stem + ".json", std::ios::binary);
    file << boardFile(board);
    file.close();
    if (!file) {
        throw std::runtime_error("could not write " + stem + ".json");
    }
    return stem;
}

std::string describeBoard(const CalibrationBoard &board, int imageWidthPx) {
    std::ostringstream text;
    text << board.columns << " x " << board.rows << " dots on " << board.widthMm << " x " << board.heightMm << " mm, "
         << "the dots " << board.dotDiameterMm << " mm across.\n"
         << "Make it at actual size, dark on light and not glossy, on something stiff. It has to be flat to "
         << std::fixed << std::setprecision(3) << flatnessNeededMm(board, imageWidthPx) << std::defaultfloat
         << std::setprecision(6) << " mm for a tenth of a pixel, when it fills a picture " << imageWidthPx
         << " px wide.\n"
         << "Then measure both check lengths on it, from the middle of one bar to the middle of the other. They are drawn "
         << board.checkLengthXMm() << " mm and " << board.checkLengthYMm()
         << " mm; what you measure is what counts, and SurView asks for it.\n";
    return text.str();
}

} // namespace patternfab
