#pragma once

#include <optional>
#include <utility>
#include <vector>

namespace patternfab {

enum class PrimitiveShape { Circle, Ellipse, Polygon };

// All coordinates and dimensions are in millimeters (physical units), not
// pixels -- pixel-space inputs (the raster path) are converted at load time
// using PhysicalParameters::imagingResolutionPxPerMm.
struct Primitive {
    PrimitiveShape shape = PrimitiveShape::Circle;
    double centerXMm = 0.0;
    double centerYMm = 0.0;
    // Circle: radiusXMm == radiusYMm. Ellipse: both used. Polygon: unused,
    // geometry lives in vertices instead.
    double radiusXMm = 0.0;
    double radiusYMm = 0.0;
    // Circle only: a light hole in the middle, which makes the dot a ring. 0 is
    // a solid dot.
    double holeRadiusMm = 0.0;
    std::vector<std::pair<double, double>> verticesMm;
};

struct PhysicalParameters {
    double specimenWidthMm = 0.0;
    double specimenHeightMm = 0.0;
    double imagingResolutionPxPerMm = 0.0;
    double targetSpeckleSizeMm = 0.0;
};

// How the camera sees black and white: how far apart the two come out, as a share
// of its whole range, and how far an edge is blurred (the sigma of a Gaussian).
struct ImagingConditions {
    double contrast = 1.0;
    double blurPx = 0.0;
};

// What a pattern was drawn to measure. Absent for a pattern from elsewhere.
struct MeasurementGoal {
    double smallestMovementMm = 0.0;
    // The patch to measure with, and the floor promised with it.
    int subsetRadiusPx = 0;
    double promisedNoiseFloorPx = 0.0;
    // What the promise assumes of the camera.
    double noiseS = 0.0;
    double noiseO = 0.0;
    ImagingConditions conditions;
};

struct Pattern {
    PhysicalParameters params;
    std::optional<MeasurementGoal> goal;
    std::vector<Primitive> primitives;
};

} // namespace patternfab
