#include "patternfab/MeasurementGoal.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>

namespace patternfab {

namespace {

// The average speckle is this much wider than the smallest one, the largest as much again.
constexpr double kAverageOverSmallest = 1.15;
// Room between two speckles, as a share of the average one: black and white come out about equal.
constexpr double kGapShare = 0.15;
// Fewer speckles across a patch than this and it can be taken for its neighbor.
constexpr double kSpecklesAcrossPatch = 3.0;
constexpr int kSmallestSubsetRadiusPx = 8;
constexpr double kMostSpeckles = 400000;
constexpr double kPi = 3.14159265358979323846;

std::string digits(double value, int count = 2) {
    std::ostringstream out;
    out << std::setprecision(count) << value;
    // Never as 1.2e+03.
    if (out.str().find('e') != std::string::npos) {
        out.str({});
        out << std::fixed << std::setprecision(value < 1.0 ? 6 : 0) << value;
    }
    return out.str();
}

std::string length(double mm) {
    return mm < 0.1 ? digits(mm * 1000.0) + " micrometers" : digits(mm, 3) + " mm";
}

// Random places, none nearer another than the two speckles and the gap between them allow, until no more go in.
std::vector<Primitive> speckles(double width, double height, double smallest, double gap) {
    // ⚑ Its own numbers from the generator's bits: the library's distributions differ between compilers, and the
    // same plan would give another pattern on another computer.
    std::mt19937 bits(20270101);
    const auto random = [&bits] { return bits() / 4294967296.0; };
    const double largest = smallest * (2.0 * kAverageOverSmallest - 1.0);
    const double cell = largest + gap;
    const int columns = std::max(1, static_cast<int>(width / cell)), rows = std::max(1, static_cast<int>(height / cell));
    std::vector<std::vector<std::size_t>> cells(static_cast<std::size_t>(columns) * rows);
    const auto at = [&](double x, double y) {
        return std::pair{std::clamp(static_cast<int>(x / width * columns), 0, columns - 1),
                         std::clamp(static_cast<int>(y / height * rows), 0, rows - 1)};
    };
    std::vector<Primitive> all;
    const auto put = [&](double x, double y, double radius) {
        if (x < radius || y < radius || x > width - radius || y > height - radius) {
            return;
        }
        const auto [column, row] = at(x, y);
        for (int r = std::max(0, row - 1); r <= std::min(rows - 1, row + 1); ++r) {
            for (int c = std::max(0, column - 1); c <= std::min(columns - 1, column + 1); ++c) {
                for (const std::size_t other : cells[static_cast<std::size_t>(r) * columns + c]) {
                    if (std::hypot(all[other].centerXMm - x, all[other].centerYMm - y) < all[other].radiusXMm + radius + gap) {
                        return;
                    }
                }
            }
        }
        cells[static_cast<std::size_t>(row) * columns + column].push_back(all.size());
        Primitive dot;
        dot.centerXMm = x;
        dot.centerYMm = y;
        dot.radiusXMm = dot.radiusYMm = radius;
        all.push_back(dot);
    };
    // Every cell is tried as often as any other, in a new place each time, so no corner is left bare by chance.
    for (int round = 0; round < 40; ++round) {
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < columns; ++c) {
                const double x = (c + random()) * width / columns, y = (r + random()) * height / rows;
                // The last rounds fill what is left with the smallest.
                const double radius = 0.5 * (round < 25 ? smallest + random() * (largest - smallest) : smallest);
                put(x, y, radius);
            }
        }
    }
    return all;
}

Pattern drawn(double width, double height, const MeasurementPlan &plan) {
    Pattern pattern;
    pattern.params.specimenWidthMm = width;
    pattern.params.specimenHeightMm = height;
    pattern.params.imagingResolutionPxPerMm = plan.pxPerMm;
    pattern.params.targetSpeckleSizeMm = plan.speckleMm;
    pattern.primitives = speckles(width, height, plan.smallestSpeckleMm, plan.gapMm);
    return pattern;
}

} // namespace

double neededNoiseFloorPx(const MeasurementGoal &goal, double pxPerMm) {
    return goal.smallestMovementMm * pxPerMm / kTimesTheNoise;
}

double shareWithin(const NoiseFloorMap &map, double neededPx) {
    std::size_t established = 0, within = 0;
    for (const double sigma : map.sigmaPx) {
        if (!std::isnan(sigma)) {
            established++;
            within += sigma <= neededPx;
        }
    }
    return established ? static_cast<double>(within) / static_cast<double>(established) : 0.0;
}

MeasurementPlan planMeasurement(const MeasurementRequest &request) {
    if (!(request.specimenWidthMm > 0.0 && request.specimenHeightMm > 0.0)) {
        throw std::runtime_error("The specimen needs a width and a height.");
    }
    if (!(request.smallestMovementMm > 0.0)) {
        throw std::runtime_error("Say how small a movement you need to see.");
    }
    if (!(request.conditions.contrast > 0.0 && request.conditions.contrast <= 1.0) || !(request.conditions.blurPx >= 0.0)) {
        throw std::runtime_error("The contrast lies between nothing and the camera's whole range.");
    }
    MeasurementPlan plan;
    plan.request = request;
    plan.pxPerMm = request.pixelsAcross / request.specimenWidthMm;
    const double shortSidePx = std::min(request.specimenWidthMm, request.specimenHeightMm) * plan.pxPerMm;
    // The grid of the measurement needs three more pixels beside a patch.
    const int roomFor = static_cast<int>((shortSidePx - 6.0) / 2.0);
    if (roomFor < kSmallestSubsetRadiusPx) {
        throw std::runtime_error("The specimen is only " + digits(std::max(0.0, shortSidePx), 3)
                                 + " pixels high in the picture, too few for a single patch. Move the camera closer, or use one "
                                   "with more pixels.");
    }

    plan.smallestSpeckleMm = std::max(kSpecklePx / kAverageOverSmallest / plan.pxPerMm, request.minFeatureSizeMm);
    plan.speckleMm = plan.smallestSpeckleMm * kAverageOverSmallest;
    plan.gapMm = std::max(kGapShare * plan.speckleMm, request.minGapMm);
    const double speckleCount =
        request.specimenWidthMm * request.specimenHeightMm / std::pow(plan.speckleMm + plan.gapMm, 2.0);
    if (speckleCount > kMostSpeckles) {
        throw std::runtime_error("That would take more than " + digits(kMostSpeckles, 6)
                                 + " speckles. Plan a part of the specimen instead.");
    }

    // A sample of the pattern is drawn and asked, as the finished one would be.
    const double sampleMm = 700.0 / plan.pxPerMm;
    const Pattern sample =
        drawn(std::min(request.specimenWidthMm, sampleMm), std::min(request.specimenHeightMm, sampleMm), plan);
    const double middleToMiddle =
        std::sqrt(sample.params.specimenWidthMm * sample.params.specimenHeightMm / std::max<std::size_t>(1, sample.primitives.size()))
        * plan.pxPerMm;
    const auto floorAt = [&](int radius) {
        const NoiseFloorSummary floor =
            summariseNoiseFloor(computeNoiseFloorMap(sample, request.noise, radius, request.conditions));
        return floor.establishedCount ? floor.typicalPx : std::numeric_limits<double>::infinity();
    };
    const double wantedPx = request.smallestMovementMm * plan.pxPerMm;
    const double needed = wantedPx / kTimesTheNoise / kPlanningMargin;
    int least = std::max(kSmallestSubsetRadiusPx, static_cast<int>(std::ceil((kSpecklesAcrossPatch * middleToMiddle - 1.0) / 2.0)));
    // At least two patches side by side on the short way, or there is no map of anything.
    const int most = std::min(kLargestSubsetRadiusPx, std::max(kSmallestSubsetRadiusPx, roomFor / 2));
    const bool tooCoarse = least > most;
    least = std::min(least, most);
    int radius = least;
    double floor = floorAt(least);
    if (floor > needed && least < most) {
        int below = least, above = most;
        floor = floorAt(most);
        if (floor <= needed) {
            while (above - below > 1) {
                const int middle = (below + above) / 2;
                if (const double here = floorAt(middle); here <= needed) {
                    above = middle;
                    floor = here;
                } else {
                    below = middle;
                }
            }
        }
        radius = above;
    }
    plan.subsetRadiusPx = radius;
    plan.noiseFloorPx = floor;

    const auto morePixels = [&](double times) {
        const double across = request.pixelsAcross * times;
        const double step = std::pow(10.0, std::floor(std::log10(across)) - 1.0);
        return digits(std::ceil(across / step) * step, 6);
    };
    if (tooCoarse) {
        plan.why = "The speckles are too large for this specimen: a patch has to hold about three across, and that is "
                   + length((2 * kSpecklesAcrossPatch * middleToMiddle) / plan.pxPerMm)
                   + " of its shorter side for two patches. Make smaller speckles, if it can be done.";
    } else if (wantedPx < kFinestMovementPx) {
        plan.why = length(request.smallestMovementMm) + " is " + digits(wantedPx) + " of a pixel here, and good photographs give "
                   "about a hundredth, whatever the pattern. Have the specimen fill about "
                   + morePixels(kFinestMovementPx / wantedPx) + " pixels across, or accept "
                   + length(std::max(kFinestMovementPx / plan.pxPerMm, plan.finestMovementMm())) + ".";
    } else if (floor > needed * kPlanningMargin) {
        plan.why = "Not with this camera at this distance: the finest movement seen is " + length(plan.finestMovementMm())
                   + ", with the largest patch there is room for. About " + morePixels(plan.finestMovementMm() / request.smallestMovementMm)
                   + " pixels across the specimen would do.";
    }
    plan.reachable = plan.why.empty();
    return plan;
}

Pattern drawPlannedPattern(const MeasurementPlan &plan) {
    Pattern pattern = drawn(plan.request.specimenWidthMm, plan.request.specimenHeightMm, plan);
    MeasurementGoal goal;
    goal.smallestMovementMm = plan.request.smallestMovementMm;
    goal.subsetRadiusPx = plan.subsetRadiusPx;
    goal.promisedNoiseFloorPx = plan.noiseFloorPx;
    goal.noiseS = plan.request.noise.S;
    goal.noiseO = plan.request.noise.O;
    goal.conditions = plan.request.conditions;
    pattern.goal = goal;
    return pattern;
}

std::string describePlan(const MeasurementPlan &plan) {
    std::ostringstream text;
    if (!plan.reachable) {
        text << plan.why << "\n\nThe best that can be done here:\n";
    }
    text << "Speckles " << length(plan.speckleMm) << " across, " << digits(plan.speckleMm * plan.pxPerMm)
         << " pixels in the picture, with at least " << length(plan.gapMm) << " between them.\n"
         << "In SurView: a subset radius of " << plan.subsetRadiusPx << " px, a patch " << length(plan.patchMm())
         << " wide. Movement that changes within less than that is averaged.\n"
         << "It sees movements from " << length(std::max(plan.finestMovementMm(), kFinestMovementPx / plan.pxPerMm))
         << " and up: three times the noise, at 95 of 100 points.\n\n"
         << "That is for a pattern that comes out as drawn, in sharp and even pictures. SurView tells afterward what was "
            "reached.\n";
    return text.str();
}

} // namespace patternfab
