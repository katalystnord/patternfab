#pragma once

#include "patternfab/Pattern.h"
#include "patternfab/UncertaintyEngine.h"

#include <string>

namespace patternfab {

// Measuring to a goal: what somebody needs to see, turned into a pattern and a
// patch size that see it. The file is specified in docs/specs/measurement-goal-v1.md
// and read by SurView.

// A movement is seen when it stands this many times above the noise.
inline constexpr double kTimesTheNoise = 3.0;
// Good photographs give about this much of a pixel, whatever the pattern: beyond it
// the lens, the light and the room decide, and nothing here knows them.
inline constexpr double kFinestMovementPx = 0.01;
// A patch is planned to do this much better than it has to: movements that fall between
// two pixels are read less well than the noise floor says (measured with SurView on
// simulated photographs: 0.0074 px where the floor says 0.0069).
inline constexpr double kPlanningMargin = 1.25;
// The average speckle is this wide in the picture where the maker allows it. Below
// some three pixels a speckle is not photographed as it is.
inline constexpr double kSpecklePx = 4.0;
// The largest patch SurView offers.
inline constexpr int kLargestSubsetRadiusPx = 100;

struct MeasurementRequest {
    double specimenWidthMm = 100.0;
    double specimenHeightMm = 25.0;
    // Of the camera's picture, across the specimen's width.
    int pixelsAcross = 2000;
    double smallestMovementMm = 0.005;
    // What the maker can do; 0 is no limit.
    double minFeatureSizeMm = 0.0;
    double minGapMm = 0.0;
    SensorNoiseProfile noise{1.2e-4, 4.0e-6};
    ImagingConditions conditions{0.6, 0.7};
};

struct MeasurementPlan {
    MeasurementRequest request;
    // Whether the goal is met. If not, `why` says so and what would help; the rest
    // is then the best that can be done.
    bool reachable = false;
    std::string why;

    double pxPerMm = 0.0;
    double speckleMm = 0.0;      // the average
    double smallestSpeckleMm = 0.0;
    double gapMm = 0.0;          // the least room between two
    int subsetRadiusPx = 0;
    // What 95 per cent of the points beat, on a sample of the pattern drawn.
    double noiseFloorPx = 0.0;

    double finestMovementMm() const { return pxPerMm > 0.0 ? kTimesTheNoise * noiseFloorPx / pxPerMm : 0.0; }
    double patchMm() const { return pxPerMm > 0.0 ? (2 * subsetRadiusPx + 1) / pxPerMm : 0.0; }
};

// Throws std::runtime_error, in words for the person asking, where the numbers
// describe nothing that could be photographed.
MeasurementPlan planMeasurement(const MeasurementRequest &request);

// The pattern of a plan: round speckles at random places, none nearer another than
// the plan's gap, over the whole specimen. The same plan gives the same pattern.
Pattern drawPlannedPattern(const MeasurementPlan &plan);

// The plan in words.
std::string describePlan(const MeasurementPlan &plan);

// The noise floor a goal asks for, in pixels.
double neededNoiseFloorPx(const MeasurementGoal &goal, double pxPerMm);

// How much of the specimen is seen well enough: of the points where a whole patch
// fits, the share at or below this floor.
double shareWithin(const NoiseFloorMap &map, double neededPx);

} // namespace patternfab
