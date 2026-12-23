#include "patternfab/CalibrationBoard.h"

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
#include <cstdio>
#include <stdexcept>

namespace patternfab {

namespace {

bool same(const BoardCell &a, const BoardCell &b) { return a.column == b.column && a.row == b.row; }

std::string sixDecimals(double value) {
    char text[64];
    std::snprintf(text, sizeof text, "%.6f", value);
    return text;
}

// As a person writes it: 110, 8.4.
std::string plain(double value) {
    std::string text = sixDecimals(value);
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.') {
        text.pop_back();
    }
    return text;
}

// ⚑ Characters whose strokes never touch. Two closed strokes enclose a light
// patch, and a light patch inside a dark outline is exactly how a reader knows a
// ring, so an ordinary 0 on a close photograph is a fourth one.
class Lettering {
public:
    // Upright, or turned to read along a vertical length.
    Lettering(std::vector<Primitive> &out, double heightMm, bool turned) : out_(out), h_(heightMm), turned_(turned) {}

    static double widthMm(const std::string &text, double heightMm) {
        double width = 0.0;
        for (const char c : text) {
            width += advance(c) * heightMm;
        }
        return width - kSpace * heightMm;
    }

    // Centered on the point given.
    void write(const std::string &text, double centerXMm, double centerYMm) {
        cx_ = centerXMm;
        cy_ = centerYMm;
        x_ = -widthMm(text, h_) / 2.0 / h_;
        for (const char c : text) {
            glyph(c);
            x_ += advance(c);
        }
    }

private:
    // In character heights.
    static constexpr double kStroke = 0.11;
    static constexpr double kGap = 0.09;
    static constexpr double kWidth = 0.65;
    static constexpr double kSpace = 0.25;

    static double advance(char c) {
        switch (c) {
        case 'm': return 1.0 + kSpace;
        case '.':
        case 'I': return kStroke + kSpace;
        case ' ': return 0.4;
        default: return kWidth + kSpace;
        }
    }

    void bar(double x0, double y0, double x1, double y1) {
        Primitive p;
        p.shape = PrimitiveShape::Polygon;
        for (const auto &[x, y] : {std::pair{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}) {
            const double along = (x_ + x) * h_;
            const double down = (y - 0.5) * h_;
            p.verticesMm.emplace_back(turned_ ? cx_ - down : cx_ + along, turned_ ? cy_ + along : cy_ + down);
        }
        out_.push_back(p);
    }

    void glyph(char c) {
        if (c == ' ') {
            return;
        }
        if (c == '.') {
            bar(0.0, 1.0 - kStroke, kStroke, 1.0);
            return;
        }
        if (c == 'I') {
            bar(0.0, 0.0, kStroke, 1.0);
            return;
        }
        if (c == 'm') {
            const double half = (1.0 - kStroke) / 2.0;
            for (int i = 0; i < 3; ++i) {
                bar(i * half, 0.4, i * half + kStroke, 1.0);
            }
            for (int i = 0; i < 2; ++i) {
                bar(i * half + kStroke + kGap, 0.4, (i + 1) * half - kGap, 0.4 + kStroke);
            }
            return;
        }
        // The seven strokes of a digital clock: top, right upper, right lower,
        // bottom, left lower, left upper, middle.
        static const char *const names = "0123456789ABCDEF";
        static const int strokes[16] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07,
                                        0x7F, 0x6F, 0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71};
        const char upper = c == 'd' ? 'D' : c;
        for (int i = 0; i < 16; ++i) {
            if (names[i] != upper) {
                continue;
            }
            const double left = kStroke + kGap;
            const double right = kWidth - kStroke - kGap;
            const double above = 0.5 - kGap / 2.0;
            const double below = 0.5 + kGap / 2.0;
            const int s = strokes[i];
            if (s & 0x01) bar(left, 0.0, right, kStroke);
            if (s & 0x02) bar(kWidth - kStroke, 0.0, kWidth, above);
            if (s & 0x04) bar(kWidth - kStroke, below, kWidth, 1.0);
            if (s & 0x08) bar(left, 1.0 - kStroke, right, 1.0);
            if (s & 0x10) bar(0.0, below, kStroke, 1.0);
            if (s & 0x20) bar(0.0, 0.0, kStroke, above);
            if (s & 0x40) bar(left, 0.5 - kStroke / 2.0, right, 0.5 + kStroke / 2.0);
            return;
        }
        throw std::logic_error(std::string("no lettering for '") + c + "'");
    }

    std::vector<Primitive> &out_;
    double h_;
    bool turned_;
    double x_ = 0.0;
    double cx_ = 0.0;
    double cy_ = 0.0;
};

Primitive box(double centerXMm, double centerYMm, double widthMm, double heightMm) {
    Primitive p;
    p.shape = PrimitiveShape::Polygon;
    const double w = widthMm / 2.0;
    const double h = heightMm / 2.0;
    p.verticesMm = {{centerXMm - w, centerYMm - h}, {centerXMm + w, centerYMm - h},
                    {centerXMm + w, centerYMm + h}, {centerXMm - w, centerYMm + h}};
    return p;
}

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
