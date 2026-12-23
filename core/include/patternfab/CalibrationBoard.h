#pragma once

#include "patternfab/Pattern.h"

#include <string>

namespace patternfab {

// A calibration board: a grid of dots at known places, three of them rings.
// The file that travels with it, and why each rule is there, is specified in
// docs/specs/calibration-board-v1.md.
struct BoardCell {
    int column = 0;
    int row = 0;
};

struct CalibrationBoard {
    int columns = 0;
    int rows = 0;
    double spacingMm = 0.0;
    double dotDiameterMm = 0.0;
    double ringHoleDiameterMm = 0.0;
    BoardCell originRing;
    BoardCell xRing;
    BoardCell yRing;
    double firstDotXMm = 0.0;
    double firstDotYMm = 0.0;
    double widthMm = 0.0;
    double heightMm = 0.0;

    double checkLengthXMm() const { return (columns - 1) * spacingMm; }
    double checkLengthYMm() const { return (rows - 1) * spacingMm; }
};

// A board from the three numbers a person chooses; everything else follows from
// the spacing. Throws std::runtime_error, in words for that person, when no
// readable board has those numbers.
CalibrationBoard designBoard(int columns, int rows, double spacingMm);

// Eight characters that name the design, printed on the board and in its file.
std::string boardId(const CalibrationBoard &board);

// The board as something every exporter can draw: dots, rings, the bars of the
// two check lengths, and the id.
Pattern boardPattern(const CalibrationBoard &board);

// The text of the file that travels with the board.
std::string boardFile(const CalibrationBoard &board);

// How far any dot may stand out of the board's plane before it can look a tenth
// of a pixel out of place, when the board fills an image this many pixels wide.
double flatnessNeededMm(const CalibrationBoard &board, int imageWidthPx);

// Writes board-<id>.svg, .dxf, .png and .json into a folder, made if it is not
// there, and returns the path they share up to the ending. Throws
// std::runtime_error when one of them cannot be written.
std::string writeBoard(const CalibrationBoard &board, const std::string &folder, double dpi);

// What a person has to know to make this board and use it: its size, how flat,
// and what to measure once it is made. For cameras this many pixels wide.
std::string describeBoard(const CalibrationBoard &board, int imageWidthPx);

} // namespace patternfab
