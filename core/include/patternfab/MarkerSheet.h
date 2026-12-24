#pragma once

#include "patternfab/Pattern.h"

#include <string>

namespace patternfab {

// Code markers to print and stand beside a specimen: ArUco, 4 x 4 cells, each a
// black square carrying a number from 0 to 249. SurView reads the number, and so
// knows which marker is which in photographs taken from different places.
//
// The pattern of each number is the one every ArUco reader knows (OpenCV's
// DICT_4X4_250), so nothing travels with the sheet but the paper.
struct MarkerSheet {
    int first = 0;
    int count = 0;
    double sideMm = 0.0; // the black square, without its white border

    int columns = 0;
    int rows = 0;
    double cellMm() const { return sideMm / 6.0; }
    // From one marker to the next: the square, the white border of one cell it
    // needs all round, and room for its number and the scissors.
    double pitchXMm() const { return 9.5 * cellMm(); }
    double pitchYMm() const { return 10.5 * cellMm(); }
    double widthMm() const { return columns * pitchXMm(); }
    double heightMm() const { return rows * pitchYMm(); }
};

// Throws std::runtime_error, in words for the person choosing, when there are no
// such numbers or no such size.
MarkerSheet designMarkerSheet(int first, int count, double sideMm);

// The cell at (column, row) of a marker's inner 4 x 4, white or not.
bool markerCellIsWhite(int number, int column, int row);

Pattern markerSheetPattern(const MarkerSheet &sheet);

// Writes markers-<first>-to-<last>-<side>mm.svg, .dxf and .png into a folder,
// made if it is not there, and returns the path they share up to the ending.
std::string writeMarkerSheet(const MarkerSheet &sheet, const std::string &folder, double dpi);

// How to print, cut and place them. `pictureMm` is how much of the scene the
// camera's picture is wide.
std::string describeMarkerSheet(const MarkerSheet &sheet, double pictureMm, int imageWidthPx);

} // namespace patternfab
