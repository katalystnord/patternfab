// From how small a movement somebody needs to see to a pattern and a patch that see it.
//
// NEGATIVE CHECKS (2027-01-01), each turned a case here red: three times the noise left out; the gap, the maker's
// smallest speckle, the blur and the contrast ignored; less than a hundredth of a pixel promised; a newer goal
// read; neighbors to the right not checked for bridges.

#include <patternfab/ConstraintEngine.h>
#include <patternfab/MeasurementGoal.h>
#include <patternfab/VectorInput.h>

#include "temp_path.h"

#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace patternfab;

namespace {

int failures = 0;

void check(bool condition, const std::string &message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << "\n";
        failures++;
    }
}

NoiseFloorMap floorOf(const Pattern &pattern) {
    return computeNoiseFloorMap(pattern, {pattern.goal->noiseS, pattern.goal->noiseO}, pattern.goal->subsetRadiusPx,
                                pattern.goal->conditions);
}

// The promise is kept by the whole pattern as drawn, not only by the sample it was planned on.
void the_pattern_drawn_keeps_its_promise() {
    MeasurementRequest request;
    const MeasurementPlan plan = planMeasurement(request);
    check(plan.reachable, "5 micrometers cannot be seen with 20 pixels to the millimeter: " + plan.why);
    const Pattern pattern = drawPlannedPattern(plan);
    const double needed = neededNoiseFloorPx(*pattern.goal, plan.pxPerMm);
    check(std::abs(needed - 0.005 * 20.0 / 3.0) < 1e-12, "what is needed is not a third of the movement");
    const double share = shareWithin(floorOf(pattern), needed);
    check(share > 0.94, "only " + std::to_string(share) + " of the pattern sees what was promised");
    check(plan.finestMovementMm() <= 0.005, "it promises less than was asked");
}

// The smaller the movement, the larger the patch, and no larger than it has to be.
void a_finer_goal_takes_a_larger_patch() {
    MeasurementRequest request;
    request.smallestMovementMm = 0.0012;
    const MeasurementPlan coarse = planMeasurement(request);
    request.smallestMovementMm = 0.0006;
    const MeasurementPlan fine = planMeasurement(request);
    check(coarse.reachable && fine.reachable, coarse.why + fine.why);
    check(fine.subsetRadiusPx > coarse.subsetRadiusPx + 3,
          std::to_string(fine.subsetRadiusPx) + " px after " + std::to_string(coarse.subsetRadiusPx));
    Pattern pattern = drawPlannedPattern(fine);
    pattern.goal->subsetRadiusPx -= 3;
    check(shareWithin(floorOf(pattern), neededNoiseFloorPx(*pattern.goal, fine.pxPerMm) / kPlanningMargin) < 0.95,
          "a patch three pixels smaller would have done");
}

// Flat pictures and soft ones take more.
void a_worse_picture_promises_less() {
    MeasurementRequest request;
    const double good = planMeasurement(request).noiseFloorPx;
    request.conditions.contrast = 0.3;
    const double flat = planMeasurement(request).noiseFloorPx;
    check(flat > 1.5 * good, "half the contrast changes nothing");
    request.conditions = {0.6, 1.5};
    check(planMeasurement(request).noiseFloorPx > 1.2 * good, "blur changes nothing");
}

void what_the_maker_cannot_make_is_not_asked_for() {
    MeasurementRequest request;
    request.minFeatureSizeMm = 0.4;
    request.minGapMm = 0.25;
    const MeasurementPlan plan = planMeasurement(request);
    const Pattern pattern = drawPlannedPattern(plan);
    const ConstraintReport report = evaluateConstraints(pattern, {0.4 - 1e-9, 0.0, 0.25 - 1e-9});
    check(report.minimumFeatureSizeViolations.empty(), "a speckle is smaller than can be made");
    check(report.bridgingViolations.empty(), "two speckles stand too close");
    check(!report.patternRequiresTiling, "the pattern does not cover the specimen");
    check(plan.subsetRadiusPx > planMeasurement({}).subsetRadiusPx, "coarse speckles take no larger patch");
    // It is dense: with room for one more anywhere, it would have been put there.
    double black = 0.0;
    for (const Primitive &dot : pattern.primitives) {
        black += 3.14159 * dot.radiusXMm * dot.radiusXMm;
    }
    check(black / 2500.0 > 0.18 && black / 2500.0 < 0.6, std::to_string(black / 2500.0) + " of it is black");
}

void a_goal_out_of_reach_is_said_with_what_would_reach_it() {
    MeasurementRequest request;
    request.pixelsAcross = 1000;
    request.smallestMovementMm = 0.0004; // 0.004 px
    const MeasurementPlan tooFine = planMeasurement(request);
    check(!tooFine.reachable && tooFine.why.find("hundredth") != std::string::npos, "0.004 px is promised: " + tooFine.why);
    check(tooFine.why.find("2500 pixels") != std::string::npos, "not how many pixels would do: " + tooFine.why);
    request.smallestMovementMm = 0.0015;
    request.conditions = {0.1, 1.5};
    const MeasurementPlan tooDim = planMeasurement(request);
    check(!tooDim.reachable && tooDim.why.find("finest movement seen is") != std::string::npos, "a dim picture reaches it: " + tooDim.why);
    check(describePlan(tooDim).find("best that can be done") != std::string::npos, "the rest is told as if it were reached");
    // Speckles as large as a sixth of the specimen's height.
    request = {};
    request.minFeatureSizeMm = 4.0;
    const MeasurementPlan tooCoarse = planMeasurement(request);
    check(!tooCoarse.reachable && tooCoarse.why.find("too large") != std::string::npos, "three speckles make a map: " + tooCoarse.why);
}

void what_makes_no_picture_is_refused() {
    const auto refusal = [](const MeasurementRequest &request) -> std::string {
        try {
            planMeasurement(request);
        } catch (const std::runtime_error &e) {
            return e.what();
        }
        return {};
    };
    MeasurementRequest request;
    check(refusal(request).empty(), "the example is refused");
    request.smallestMovementMm = 0.0;
    check(refusal(request).find("how small") != std::string::npos, "no movement is no goal");
    request = {};
    request.pixelsAcross = 60;
    check(refusal(request).find("15 pixels high") != std::string::npos, refusal(request));
    request = {};
    request.specimenHeightMm = 0.0;
    check(!refusal(request).empty(), "a specimen without a height");
    request = {};
    request.specimenWidthMm = request.specimenHeightMm = 1000.0;
    request.pixelsAcross = 10000;
    check(refusal(request).find("speckles") != std::string::npos, "millions of speckles are drawn");
}

void the_goal_goes_with_the_file() {
    const MeasurementPlan plan = planMeasurement({});
    const Pattern pattern = drawPlannedPattern(plan);
    const std::string path = tempPath("goal.json");
    savePatternToVectorFile(pattern, path);
    const Pattern back = loadPatternFromVectorFile(path);
    check(back.primitives.size() == pattern.primitives.size(), "speckles were lost");
    check(std::abs(back.primitives.at(7).centerXMm - pattern.primitives.at(7).centerXMm) < 1e-4, "a speckle moved");
    check(back.goal.has_value() && back.goal->smallestMovementMm == 0.005 && back.goal->subsetRadiusPx == plan.subsetRadiusPx
              && back.goal->promisedNoiseFloorPx == plan.noiseFloorPx && back.goal->conditions.contrast == 0.6
              && back.goal->conditions.blurPx == 0.7 && back.goal->noiseS == 1.2e-4 && back.goal->noiseO == 4.0e-6,
          "the goal came back changed");
    check(back.params.imagingResolutionPxPerMm == plan.pxPerMm, "the scale came back changed");

    // The other shapes too, and no goal where there was none.
    Pattern mixed;
    mixed.params = {10.0, 5.0, 20.0, 0.5};
    Primitive ellipse{PrimitiveShape::Ellipse, 1.0, 2.0, 0.3, 0.2, 0.0, {}};
    Primitive ring{PrimitiveShape::Circle, 3.0, 4.0, 0.5, 0.5, 0.2, {}};
    Primitive triangle;
    triangle.shape = PrimitiveShape::Polygon;
    triangle.verticesMm = {{0.0, 0.0}, {1.0, 0.0}, {0.0, 2.0}};
    mixed.primitives = {ellipse, ring, triangle};
    savePatternToVectorFile(mixed, path);
    const Pattern same = loadPatternFromVectorFile(path);
    check(!same.goal.has_value(), "a goal out of nowhere");
    check(same.primitives.at(0).radiusYMm == 0.2 && same.primitives.at(1).holeRadiusMm == 0.2
              && same.primitives.at(2).verticesMm == triangle.verticesMm,
          "a shape came back changed");

    // A goal of a kind not known is not read as if it were.
    std::ifstream in(path);
    std::stringstream all;
    all << in.rdbuf();
    in.close();
    std::ofstream(path) << R"({"measurementGoal":{"formatVersion":2},)" << all.str().substr(1);
    try {
        loadPatternFromVectorFile(path);
        check(false, "a newer goal is read");
    } catch (const std::runtime_error &e) {
        check(std::string(e.what()).find("newer") != std::string::npos, e.what());
    }
}

// A hundred thousand speckles, checked for making in seconds and not minutes, and none missed.
void a_large_pattern_is_checked_quickly() {
    MeasurementRequest request;
    request.specimenHeightMm = 100.0;
    const Pattern pattern = drawPlannedPattern(planMeasurement(request));
    check(pattern.primitives.size() > 80000, std::to_string(pattern.primitives.size()) + " speckles");
    const auto start = std::chrono::steady_clock::now();
    ManufacturingConstraints limits;
    limits.minBridgeWidthMm = 0.05;
    const std::size_t found = checkStencilBridging(pattern, limits).size();
    check(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < 5.0, "it takes too long");
    // The first two thousand against all, one by one.
    std::size_t near = 0, byHand = 0;
    for (std::size_t i = 0; i < 2000; ++i) {
        for (std::size_t j = i + 1; j < pattern.primitives.size(); ++j) {
            const Primitive &a = pattern.primitives[i], &b = pattern.primitives[j];
            byHand += std::hypot(a.centerXMm - b.centerXMm, a.centerYMm - b.centerYMm) - a.radiusXMm - b.radiusXMm < 0.05;
        }
    }
    for (const BridgingViolation &one : checkStencilBridging(pattern, limits)) {
        near += one.primitiveIndexA < 2000;
    }
    check(near == byHand && byHand > 100 && found > near, std::to_string(near) + " found of " + std::to_string(byHand));
}

} // namespace

int main(int argc, char *argv[]) {
    the_pattern_drawn_keeps_its_promise();
    a_finer_goal_takes_a_larger_patch();
    a_worse_picture_promises_less();
    what_the_maker_cannot_make_is_not_asked_for();
    a_goal_out_of_reach_is_said_with_what_would_reach_it();
    what_makes_no_picture_is_refused();
    the_goal_goes_with_the_file();
    a_large_pattern_is_checked_quickly();
    if (argc > 1) {
        for (const double mm : {0.02, 0.005, 0.002, 0.0008, 0.0003}) {
            MeasurementRequest request;
            request.smallestMovementMm = mm;
            std::cout << "--- " << mm << " mm\n" << describePlan(planMeasurement(request)) << "\n";
        }
    }
    std::cout << (failures == 0 ? "All measurement goal checks passed\n" : "FAILED\n");
    return failures == 0 ? 0 : 1;
}
