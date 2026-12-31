#include <patternfab/CalibrationBoard.h>
#include <patternfab/ConstraintEngine.h>
#include <patternfab/DxfExport.h>
#include <patternfab/PngExport.h>
#include <patternfab/SvgExport.h>
#include <patternfab/VectorInput.h>

#include "PrimitiveGeometry.h"
#include "ReliefField.h"

#include <QImage>

#include <nlohmann/json.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

// NEGATIVE CHECKS (2026-12-23), each of which turned a case here red: strokes that
// touch; a DXF with y pointing down; a ring filled in; a square board let through;
// a check length drawn over the last column, or half a stroke too long; a number
// left out of the id; the hole made smaller against bleed, left out of the finest
// feature, or given a bump on the stamp.

namespace {

int failures = 0;

void check(bool condition, const std::string &message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << std::endl;
        ++failures;
    }
}

bool near(double a, double b, double tolerance = 1e-9) { return std::fabs(a - b) < tolerance; }

std::string readAll(const std::string &path) {
    std::ifstream file(path);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

// How many separate light patches the picture holds, counting the background.
int lightPatches(const QImage &image) {
    const int w = image.width();
    const int h = image.height();
    std::vector<char> seen(static_cast<size_t>(w) * h, 0);
    int patches = 0;
    std::vector<int> stack;
    const auto light = [&](int i) { return qGray(image.pixel(i % w, i / w)) > 127; };
    for (int start = 0; start < w * h; ++start) {
        if (seen[start] || !light(start)) {
            continue;
        }
        ++patches;
        seen[start] = 1;
        stack.push_back(start);
        while (!stack.empty()) {
            const int i = stack.back();
            stack.pop_back();
            const int x = i % w;
            for (const int n : {x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, i - w, i + w}) {
                if (n >= 0 && n < w * h && !seen[n] && light(n)) {
                    seen[n] = 1;
                    stack.push_back(n);
                }
            }
        }
    }
    return patches;
}

void aRingIsDarkRoundALightMiddleInEveryExport() {
    patternfab::Pattern pattern;
    pattern.params.specimenWidthMm = 20.0;
    pattern.params.specimenHeightMm = 10.0;
    patternfab::Primitive ring;
    ring.centerXMm = 6.0;
    ring.centerYMm = 3.0;
    ring.radiusXMm = ring.radiusYMm = 2.0;
    ring.holeRadiusMm = 1.0;
    pattern.primitives.push_back(ring);

    patternfab::exportPatternToPng(pattern, "ring.png", 254.0); // 10 px per mm
    const QImage image("ring.png");
    check(qGray(image.pixel(60, 30)) > 250, "PNG: the middle of a ring is light");
    check(qGray(image.pixel(75, 30)) < 5, "PNG: its wall is dark");

    // Negative check: drawn as a white disc on top it looks the same on screen,
    // and a laser cutter reads two overlapping cuts.
    patternfab::exportPatternToSvg(pattern, "ring.svg");
    const std::string svg = readAll("ring.svg");
    check(svg.find("evenodd") != std::string::npos, "SVG: a ring is one shape with a hole in it");
    check(svg.find("fill=\"#ffffff\"") == std::string::npos, "SVG: and nothing is painted white over it");

    patternfab::exportPatternToDxf(pattern, "ring.dxf");
    std::istringstream dxf(readAll("ring.dxf"));
    int circles = 0;
    for (std::string line; std::getline(dxf, line);) {
        circles += line.find("CIRCLE") != std::string::npos;
    }
    check(circles == 2, "DXF: a ring is two circles");

    check(patternfab::bumpHeightAt(6.0, 3.0, ring, 1.0) == 0.0, "a stamp has no bump in the middle of a ring");
    check(patternfab::bumpHeightAt(7.5, 3.0, ring, 1.0) > 0.0, "and has one on its wall");
    check(near(patternfab::featureSizeMm(ring), 1.0), "the finest part of a ring is its wall, not its diameter");
    ring.holeRadiusMm = 0.2;
    check(near(patternfab::featureSizeMm(ring), 0.4), "or its hole, where that is finer");

    // Ink spreads into the hole as well as outward.
    patternfab::ManufacturingConstraints constraints;
    constraints.bleedCompensationMm = 0.1;
    const patternfab::Pattern eased = patternfab::applyBleedCompensation(pattern, constraints);
    check(near(eased.primitives[0].radiusXMm, 1.9) && near(eased.primitives[0].holeRadiusMm, 1.1),
          "bleed compensation makes the hole larger as it makes the dot smaller");

    std::ofstream("ring.json") << R"({"physicalParameters":{"specimenWidthMm":20,"specimenHeightMm":10,
        "imagingResolutionPxPerMm":10,"targetSpeckleSizeMm":1},"primitives":[
        {"shape":"circle","centerXMm":1,"centerYMm":1,"radiusMm":0.5,"holeRadiusMm":0.2},
        {"shape":"circle","centerXMm":3,"centerYMm":1,"radiusMm":0.5}]})";
    const patternfab::Pattern read = patternfab::loadPatternFromVectorFile("ring.json");
    check(near(read.primitives[0].holeRadiusMm, 0.2) && read.primitives[1].holeRadiusMm == 0.0,
          "a pattern file can hold a ring, and a dot without one stays solid");
}

// Negative check: exported y down, as it was, the drawing opens mirrored.
void aDxfIsNotTheMirrorImageOfTheSvg() {
    patternfab::Pattern pattern;
    pattern.params.specimenWidthMm = 20.0;
    pattern.params.specimenHeightMm = 10.0;
    patternfab::Primitive dot;
    dot.centerXMm = 6.0;
    dot.centerYMm = 3.0;
    dot.radiusXMm = dot.radiusYMm = 0.5;
    pattern.primitives.push_back(dot);
    patternfab::exportPatternToDxf(pattern, "up.dxf");
    std::istringstream text(readAll("up.dxf"));
    double y = -1.0;
    bool inCircle = false;
    for (std::string line; std::getline(text, line);) {
        if (line.find("CIRCLE") != std::string::npos) {
            inCircle = true;
        } else if (inCircle && line.find_first_not_of(' ') != std::string::npos &&
                   line.substr(line.find_first_not_of(' ')).rfind("20", 0) == 0 && y < 0) {
            std::getline(text, line);
            y = std::stod(line);
        }
    }
    check(near(y, 7.0, 1e-4), "3 mm below the top is 7 mm above the bottom, DXF's y pointing up; got " + std::to_string(y));
}

void aBoardHasEveryDotWhereItsFileSaysItIs() {
    const patternfab::CalibrationBoard board = patternfab::designBoard(12, 9, 10.0);
    const nlohmann::json file = nlohmann::json::parse(patternfab::boardFile(board));
    check(file.at("format") == "calibration-board" && file.at("format_version") == 1, "the file says what it is");

    const patternfab::Pattern pattern = patternfab::boardPattern(board);
    check(near(pattern.params.specimenWidthMm, file.at("board_size_mm")[0].get<double>()) &&
              near(pattern.params.specimenHeightMm, file.at("board_size_mm")[1].get<double>()),
          "the drawing is as large as the file says");

    int found = 0;
    int rings = 0;
    for (int row = 0; row < file.at("rows").get<int>(); ++row) {
        for (int column = 0; column < file.at("columns").get<int>(); ++column) {
            const double x = file.at("first_dot_mm")[0].get<double>() + column * file.at("spacing_mm").get<double>();
            const double y = file.at("first_dot_mm")[1].get<double>() + row * file.at("spacing_mm").get<double>();
            const nlohmann::json cell = {column, row};
            const bool ring = cell == file.at("origin_ring") || cell == file.at("x_ring") || cell == file.at("y_ring");
            for (const patternfab::Primitive &dot : pattern.primitives) {
                if (dot.shape == patternfab::PrimitiveShape::Circle && near(dot.centerXMm, x) && near(dot.centerYMm, y)) {
                    ++found;
                    rings += ring;
                    check(near(2.0 * dot.radiusXMm, file.at("dot_diameter_mm").get<double>()), "a dot has the stated size");
                    check(near(2.0 * dot.holeRadiusMm, ring ? file.at("ring_hole_diameter_mm").get<double>() : 0.0),
                          "exactly the stated dots are rings");
                }
            }
        }
    }
    check(found == 108, "108 dots, each once; got " + std::to_string(found));
    check(rings == 3, "three rings");
}

void theCheckLengthsRunFromTheMiddleOfOneBarToTheMiddleOfTheOther() {
    const patternfab::CalibrationBoard board = patternfab::designBoard(12, 9, 10.0);
    const nlohmann::json file = nlohmann::json::parse(patternfab::boardFile(board));
    check(near(file.at("check_lengths_mm")[0].get<double>(), 110.0) && near(file.at("check_lengths_mm")[1].get<double>(), 80.0),
          "a 12 by 9 board at 10 mm has check lengths of 110 and 80 mm");
    // The first four polygons are the bars: two for x, two for y.
    std::vector<std::pair<double, double>> middles;
    for (const patternfab::Primitive &p : patternfab::boardPattern(board).primitives) {
        if (p.shape == patternfab::PrimitiveShape::Polygon && middles.size() < 4) {
            middles.push_back(patternfab::effectiveCenter(p));
        }
    }
    check(near(middles[1].first - middles[0].first, 110.0) && near(middles[1].second, middles[0].second),
          "the bars along x are 110 mm apart");
    check(near(middles[3].second - middles[2].second, 80.0) && near(middles[3].first, middles[2].first),
          "the bars along y are 80 mm apart");
}

// Negative check: digits whose strokes touch put a light patch inside every 0,
// 6, 8, 9, A, b and d.
void nothingOnABoardButItsRingsHoldsAnEnclosedLightPatch() {
    for (const int columns : {8, 9, 12, 14}) { // four ids, so that many digits
        const patternfab::CalibrationBoard board = patternfab::designBoard(columns, 6, 10.0);
        patternfab::exportPatternToPng(patternfab::boardPattern(board), "board.png", 254.0);
        const int patches = lightPatches(QImage("board.png"));
        check(patches == 4, "the background and three holes, and nothing else, on board " + patternfab::boardId(board) +
                                "; got " + std::to_string(patches));
    }
}

void nothingOnABoardTouchesAnythingElseOrLeavesTheBoard() {
    for (const auto &[columns, rows, spacing] : {std::tuple{12, 9, 10.0}, {7, 5, 1.5}, {30, 20, 25.0}}) {
        const patternfab::CalibrationBoard board = patternfab::designBoard(columns, rows, spacing);
        const patternfab::Pattern pattern = patternfab::boardPattern(board);
        const patternfab::BoundingBox box = patternfab::computeBoundingBox(pattern);
        check(box.minXMm > 0 && box.minYMm > 0 && box.maxXMm < board.widthMm && box.maxYMm < board.heightMm,
              "everything is on the board");
        const auto &all = pattern.primitives;
        for (size_t i = 0; i < all.size(); ++i) {
            for (size_t j = i + 1; j < all.size(); ++j) {
                double a[4] = {1e9, 1e9, -1e9, -1e9};
                double b[4] = {1e9, 1e9, -1e9, -1e9};
                patternfab::expandForPrimitive(all[i], a[0], a[1], a[2], a[3]);
                patternfab::expandForPrimitive(all[j], b[0], b[1], b[2], b[3]);
                if (a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3]) {
                    check(false, "two marks overlap on a " + std::to_string(columns) + " by " + std::to_string(rows) + " board");
                    return;
                }
            }
        }
    }
}

void aBoardsIdNamesItsDesign() {
    const patternfab::CalibrationBoard board = patternfab::designBoard(12, 9, 10.0);
    const std::string id = patternfab::boardId(board);
    check(nlohmann::json::parse(patternfab::boardFile(board)).at("id") == id, "the file carries the id");
    check(id == patternfab::boardId(patternfab::designBoard(12, 9, 10.0)), "the same design has the same id");
    // Worked out by another program from the text in the specification.
    check(id == "CFAEF2C3", "the id is the one the specification gives; got " + id);
    // Each number in turn, or a board could be read with another board's file.
    int same = 0;
    for (int which = 0; which < 15; ++which) {
        patternfab::CalibrationBoard other = board;
        switch (which) {
        case 0: other.columns++; break;
        case 1: other.rows++; break;
        case 2: other.spacingMm += 0.001; break;
        case 3: other.dotDiameterMm += 0.001; break;
        case 4: other.ringHoleDiameterMm += 0.001; break;
        case 5: other.originRing.column++; break;
        case 6: other.originRing.row++; break;
        case 7: other.xRing.column--; break;
        case 8: other.xRing.row++; break;
        case 9: other.yRing.row--; break;
        case 10: other.firstDotXMm += 0.001; break;
        case 11: other.firstDotYMm += 0.001; break;
        case 12: other.widthMm += 0.001; break;
        case 13: other.heightMm += 0.001; break;
        case 14: other.yRing.column++; break;
        }
        same += patternfab::boardId(other) == id;
    }
    check(same == 0, "changing any number changes the id");
}

std::string refusal(int columns, int rows, double spacing) {
    try {
        patternfab::designBoard(columns, rows, spacing);
    } catch (const std::exception &e) {
        return e.what();
    }
    return "";
}

void aBoardNobodyCouldReadIsRefusedInWords() {
    check(refusal(9, 9, 10.0).find("more columns than rows") != std::string::npos, "a square board is refused");
    check(refusal(8, 9, 10.0).find("more columns than rows") != std::string::npos, "so is one taller than wide");
    check(refusal(6, 4, 10.0).find("5 rows") != std::string::npos, "so is one with no room for its rings");
    check(refusal(12, 9, 0.0).find("spacing") != std::string::npos, "so is one without a spacing");
    check(refusal(12, 9, std::nan("")).find("spacing") != std::string::npos, "or with one that is no number");
    check(refusal(6, 5, 0.5).empty(), "the smallest board there is, is made");
}

void aBoardIsWrittenWithItsFileAndSaysWhatToMeasure() {
    const auto folder = std::filesystem::temp_directory_path() / "patternfab-test-board" / "new";
    std::filesystem::remove_all(folder.parent_path());
    const auto board = patternfab::designBoard(9, 6, 5.0);
    const std::string stem = patternfab::writeBoard(board, folder.string(), 300.0);
    for (const char *ending : {".svg", ".dxf", ".png", ".json"}) {
        check(std::filesystem::exists(stem + ending), std::string("no ") + ending + " was written");
    }
    std::ifstream file(stem + ".json");
    std::stringstream text;
    text << file.rdbuf();
    file.close();  // or Windows will not let it be taken away below
    check(text.str() == patternfab::boardFile(board), "the file written is not the board's file");
    check(stem.find(patternfab::boardId(board)) != std::string::npos, "the files are not named by the id");

    // A folder that cannot be made, because a file has its name.
    try {
        patternfab::writeBoard(board, stem + ".json", 300.0);
        check(false, "writing into a file went without a word");
    } catch (const std::runtime_error &e) {
        check(std::string(e.what()).find(".json") != std::string::npos, "the refusal does not say where");
    }
    std::filesystem::remove_all(folder.parent_path());

    const std::string said = patternfab::describeBoard(board, 1000);
    check(said.find("40 mm and 25 mm") != std::string::npos, "the check lengths are not said: " + said);
    check(said.find("9 x 6 dots") != std::string::npos, "the board is not described: " + said);
}

void theFlatnessAskedForIsATenthOfAPixel() {
    patternfab::CalibrationBoard board = patternfab::designBoard(12, 9, 10.0);
    board.widthMm = 130.0;
    check(near(patternfab::flatnessNeededMm(board, 2600), 0.005), "130 mm over 2600 px: 0.005 mm");
}

} // namespace

int main() {
    aRingIsDarkRoundALightMiddleInEveryExport();
    aDxfIsNotTheMirrorImageOfTheSvg();
    aBoardHasEveryDotWhereItsFileSaysItIs();
    theCheckLengthsRunFromTheMiddleOfOneBarToTheMiddleOfTheOther();
    nothingOnABoardButItsRingsHoldsAnEnclosedLightPatch();
    nothingOnABoardTouchesAnythingElseOrLeavesTheBoard();
    aBoardsIdNamesItsDesign();
    aBoardNobodyCouldReadIsRefusedInWords();
    aBoardIsWrittenWithItsFileAndSaysWhatToMeasure();
    theFlatnessAskedForIsATenthOfAPixel();
    if (failures == 0) {
        std::cout << "All calibration board tests passed." << std::endl;
        return 0;
    }
    return 1;
}
