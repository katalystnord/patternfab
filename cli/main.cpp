// patternfab-cli: a thin end-to-end driver over patternfab-core.
//
// Runs one pattern through the entire fabrication pipeline exactly as the
// GUI (Phase 5) will orchestrate it: ingest -> constraint report -> bleed
// compensation -> all four export formats -> sensor-physics uncertainty.
// Its purpose is twofold: a manual smoke tool ("does a real pattern survive
// the whole chain?"), and a worked example of the core call sequence the GUI
// wraps.
//
// The process parameters below (constraints, DPI, relief, sensor noise) are
// illustrative demo values, NOT defaults baked into the library -- every one
// of them is caller-supplied precisely because it depends on the specific
// printer/laser/camera in use (see the header comments in ConstraintEngine.h,
// StlExport.h, UncertaintyEngine.h). The GUI will collect them from the user.

#include <patternfab/CalibrationBoard.h>
#include <patternfab/MarkerSheet.h>
#include <patternfab/MeasurementGoal.h>
#include <patternfab/ConstraintEngine.h>
#include <patternfab/Core.h>
#include <patternfab/DxfExport.h>
#include <patternfab/PngExport.h>
#include <patternfab/Pattern.h>
#include <patternfab/StlExport.h>
#include <patternfab/SvgExport.h>
#include <patternfab/UncertaintyEngine.h>

#include <algorithm>
#include <patternfab/VectorInput.h>

#include <filesystem>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

// A calibration board: the drawings, and the file that travels with them.
static int makeBoard(int argc, char *argv[]) {
    try {
        const patternfab::CalibrationBoard board =
            patternfab::designBoard(std::stoi(argv[2]), std::stoi(argv[3]), std::stod(argv[4]));
        const double dpi = argc > 6 ? std::stod(argv[6]) : 1200.0;
        const std::string stem = patternfab::writeBoard(board, argv[5], dpi);
        std::cout << "Calibration board " << patternfab::boardId(board) << "\n"
                  << "  " << stem << ".svg, .dxf, .png (" << dpi << " dpi)\n"
                  << "  " << stem << ".json, which goes with the board\n\n"
                  << patternfab::describeBoard(board, 2448);
        return 0;
    } catch (const std::invalid_argument &) {
        std::cerr << "error: columns, rows, spacing and dpi must be numbers\n";
    } catch (const std::exception &e) {
        std::cerr << "error: " << e.what() << "\n";
    }
    return 1;
}

// Code markers, to stand beside a specimen.
static int makeMarkers(int argc, char *argv[]) {
    try {
        const patternfab::MarkerSheet sheet =
            patternfab::designMarkerSheet(std::stoi(argv[2]), std::stoi(argv[3]), std::stod(argv[4]));
        const double dpi = argc > 6 ? std::stod(argv[6]) : 600.0;
        const std::string stem = patternfab::writeMarkerSheet(sheet, argv[5], dpi);
        std::cout << stem << ".svg, .dxf, .png (" << dpi << " dpi)\n\n"
                  << patternfab::describeMarkerSheet(sheet, 0.0, 0);
        return 0;
    } catch (const std::invalid_argument &) {
        std::cerr << "error: the first number, how many, the size and dpi must be numbers\n";
    } catch (const std::exception &e) {
        std::cerr << "error: " << e.what() << "\n";
    }
    return 1;
}

// A pattern for what somebody needs to see.
static int makePlanned(int argc, char *argv[]) {
    try {
        patternfab::MeasurementRequest request;
        request.specimenWidthMm = std::stod(argv[2]);
        request.specimenHeightMm = std::stod(argv[3]);
        request.pixelsAcross = std::stoi(argv[4]);
        request.smallestMovementMm = std::stod(argv[5]);
        request.minFeatureSizeMm = argc > 7 ? std::stod(argv[7]) : 0.0;
        request.minGapMm = argc > 8 ? std::stod(argv[8]) : 0.0;
        const patternfab::MeasurementPlan plan = patternfab::planMeasurement(request);
        std::cout << patternfab::describePlan(plan);
        const patternfab::Pattern pattern = patternfab::drawPlannedPattern(plan);
        patternfab::savePatternToVectorFile(pattern, argv[6]);
        std::cout << "\n" << pattern.primitives.size() << " speckles in " << argv[6]
                  << ". Open it in PatternFab to make it, and in SurView to measure with it.\n";
        return plan.reachable ? 0 : 3;
    } catch (const std::invalid_argument &) {
        std::cerr << "error: the sizes and the number of pixels must be numbers\n";
    } catch (const std::exception &e) {
        std::cerr << "error: " << e.what() << "\n";
    }
    return 1;
}

int main(int argc, char *argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--version") {
        std::cout << "PatternFab " << patternfab::coreVersion() << "\n";
        return 0;
    }
    if (argc >= 2 && std::string(argv[1]) == "board" && (argc == 6 || argc == 7)) {
        return makeBoard(argc, argv);
    }
    if (argc >= 2 && std::string(argv[1]) == "markers" && (argc == 6 || argc == 7)) {
        return makeMarkers(argc, argv);
    }
    if (argc >= 7 && argc <= 9 && std::string(argv[1]) == "plan") {
        return makePlanned(argc, argv);
    }
    if (argc != 3) {
        std::cerr << "usage: patternfab-cli <pattern.json> <output-dir>\n"
                  << "  Runs a PatternFab vector pattern through the full\n"
                  << "  ingest -> constrain -> export -> uncertainty pipeline,\n"
                  << "  writing SVG/DXF/PNG/STL into <output-dir>.\n\n"
                  << "       patternfab-cli plan <width-mm> <height-mm> <pixels-across-the-width>\n"
                  << "                      <smallest-movement-mm> <pattern.json> [smallest-speckle-mm] [smallest-gap-mm]\n"
                  << "  Draws a pattern that lets a camera see movements that small. Ends with 3 if none can.\n\n"
                  << "       patternfab-cli board <columns> <rows> <spacing-mm> <output-dir> [dpi]\n"
                  << "  Makes a camera calibration board and the file that goes with it.\n\n"
                  << "       patternfab-cli markers <first-number> <how-many> <size-mm> <output-dir> [dpi]\n"
                  << "  Makes a sheet of numbered code markers that SurView can read.\n";
        return 2;
    }
    const std::string patternPath = argv[1];
    const fs::path outDir = argv[2];

    try {
        fs::create_directories(outDir);

        // --- 1. Ingest -------------------------------------------------
        const patternfab::Pattern pattern = patternfab::loadPatternFromVectorFile(patternPath);
        const auto &p = pattern.params;
        std::cout << "Loaded " << pattern.primitives.size() << " primitives\n"
                  << "  specimen        " << p.specimenWidthMm << " x " << p.specimenHeightMm << " mm\n"
                  << "  imaging res     " << p.imagingResolutionPxPerMm << " px/mm\n"
                  << "  target speckle  " << p.targetSpeckleSizeMm << " mm\n";

        const patternfab::BoundingBox bbox = patternfab::computeBoundingBox(pattern);
        std::cout << "  pattern extent  [" << bbox.minXMm << ", " << bbox.minYMm << "] .. ["
                  << bbox.maxXMm << ", " << bbox.maxYMm << "] mm\n";

        // --- 2. Constraint report -------------------------------------
        // Demo constraints: a resin-print stamp/stencil process.
        patternfab::ManufacturingConstraints constraints;
        constraints.minFeatureSizeMm = 0.15;      // finest reliable resin feature
        constraints.bleedCompensationMm = 0.03;   // ink/casting spread to erode away
        constraints.minBridgeWidthMm = 0.20;      // thinnest safe material web

        const patternfab::ConstraintReport report =
            patternfab::evaluateConstraints(pattern, constraints);
        std::cout << "\nConstraint report (demo process values):\n"
                  << "  requires tiling         " << (report.patternRequiresTiling ? "YES (periodicity risk)" : "no")
                  << "\n  min-feature violations   " << report.minimumFeatureSizeViolations.size()
                  << "\n  bridging violations      " << report.bridgingViolations.size() << "\n";

        // --- 3. Bleed compensation ------------------------------------
        const patternfab::Pattern compensated =
            patternfab::applyBleedCompensation(pattern, constraints);

        // --- 4. Exports ------------------------------------------------
        const std::string svg = (outDir / "pattern.svg").string();
        const std::string dxf = (outDir / "pattern.dxf").string();
        const std::string png = (outDir / "pattern.png").string();
        const std::string stl = (outDir / "pattern.stl").string();

        patternfab::exportPatternToSvg(compensated, svg);
        patternfab::exportPatternToDxf(compensated, dxf);

        const double dpi = 600.0; // direct-write / decal raster resolution
        patternfab::exportPatternToPng(compensated, png, dpi);

        patternfab::ReliefParameters relief;
        relief.baseThicknessMm = 2.0;
        relief.bumpHeightMm = 0.8;
        relief.meshResolutionPerMm = 8.0;
        patternfab::exportPatternToStl(compensated, stl, relief);

        std::cout << "\nExported:\n"
                  << "  " << svg << "\n"
                  << "  " << dxf << "\n"
                  << "  " << png << " (" << dpi << " dpi)\n"
                  << "  " << stl << " (base " << relief.baseThicknessMm
                  << " mm, bump " << relief.bumpHeightMm << " mm)\n";

        // --- 5. Sensor-physics uncertainty ----------------------------
        // Demo noise profile: a mid-range phone sensor at moderate ISO.
        patternfab::SensorNoiseProfile noise;
        noise.S = 1.2e-4;
        noise.O = 4.0e-6;
        const patternfab::UncertaintyMap umap =
            patternfab::computeUncertaintyMap(pattern, noise);
        // ⚑ Reported as a DISTRIBUTION, with the flat-pixel share named for
        // what it is. The obvious headline -- the fraction of pixels below
        // some confidence -- is near 100% for a good speckle pattern and a bad
        // one alike, because most pixels of any speckle pattern lie inside a
        // dot or in the background and carry no intensity gradient at all. A
        // number that cannot tell the two apart is worse than no number: it
        // reads as a failing grade on a pattern that is fine.
        //
        // What carries the information is the confidence where there IS an
        // edge to correlate, so the percentiles are printed too. No threshold
        // is invented here for what counts as good: that depends on the
        // correlation algorithm and the strain accuracy being chased, which is
        // why lowConfidenceFraction() takes the level from its caller.
        std::vector<double> sorted = umap.confidence;
        std::sort(sorted.begin(), sorted.end());
        const auto percentile = [&sorted](double fraction) {
            if (sorted.empty()) {
                return 0.0;
            }
            const size_t index = static_cast<size_t>(
                fraction * static_cast<double>(sorted.size() - 1));
            return sorted[index];
        };
        const double lowFrac = patternfab::lowConfidenceFraction(umap, 1.0);
        std::cout << "\nUncertainty map " << umap.widthPx << " x " << umap.heightPx
                  << " px, per-pixel confidence (gradient over sensor noise):\n"
                  << "  median            " << percentile(0.50) << "\n"
                  << "  90th percentile   " << percentile(0.90) << "\n"
                  << "  99th percentile   " << percentile(0.99) << "\n"
                  << "  below 1.0         " << (lowFrac * 100.0) << "% of pixels\n"
                  << "\n  The last line is not a quality score. Most pixels of any\n"
                  << "  speckle pattern are flat -- inside a dot or in the background --\n"
                  << "  and correlation works over subsets, not single pixels, so a high\n"
                  << "  share here is expected rather than a fault.\n";

        // --- 6. The same physics, as DIC's own figure ------------------
        // ⚑ The number above is dimensionless and its threshold is invented by
        // its caller, so it cannot be compared with anything -- least of all
        // with what the pattern achieves once fabricated. This one can: it is
        // sigma, a displacement noise floor in PIXELS, by the same definition
        // SurView measures after a run. Design-time and measured, same units,
        // side by side.
        const int subsetRadiusPx = patternfab::kSubsetRadiusPx;
        const patternfab::NoiseFloorMap floorMap =
            patternfab::computeNoiseFloorMap(pattern, noise, subsetRadiusPx);
        const patternfab::NoiseFloorSummary floor =
            patternfab::summariseNoiseFloor(floorMap);

        std::cout << "\nDisplacement noise floor at a " << subsetRadiusPx
                  << " px subset radius (DIC's sigma, lower is better):\n";
        if (floor.establishedCount == 0) {
            // ⚑ Not a zero and not a shrug. Nowhere on this pattern has
            // gradient in BOTH directions, so it cannot measure displacement at
            // all -- which a gradient-magnitude score cannot tell you.
            std::cout << "  none established anywhere. This pattern has no\n"
                      << "  gradient in one of the two directions, so it cannot\n"
                      << "  resolve displacement in that direction at all.\n";
        } else {
            // ⚑ A RANGE TO THE 95th PERCENTILE, and deliberately NOT the
            // worst value. A subset lying almost entirely on blank background
            // still has a trace of gradient, so it is established and its floor
            // is enormous -- on this sample the worst is about 945000 px, which
            // is arithmetic rather than information. SurView made exactly this
            // mistake once on a measured field, where one such point made an
            // excellent run report "at worst one part in 3".
            //
            // The share that established anything is the other half of the
            // story, and the more useful half for a designer: it says how much
            // of the specimen this pattern can measure at all.
            std::cout << "  " << floor.bestPx << " to " << floor.typicalPx
                      << " px for 95% of them\n"
                      << "  established at    " << floor.establishedCount << " of "
                      << floor.totalCount << " points ("
                      << (100.0 * floor.establishedCount / floor.totalCount)
                      << "% of the specimen)\n"
                      << "\n  An UPPER BOUND, not a prediction. This is an ideal\n"
                      << "  rendering; real ink, a real substrate and real focus all\n"
                      << "  make it worse. Measure the fabricated pattern and the\n"
                      << "  difference is the fabrication and imaging penalty.\n";
        }

        std::cout << "\nPipeline OK.\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
