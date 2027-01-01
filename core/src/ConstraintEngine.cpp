#include "patternfab/ConstraintEngine.h"

#include "PrimitiveGeometry.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <stdexcept>

namespace patternfab {

namespace {

constexpr double kExtentEpsilonMm = 1e-9;


} // namespace

BoundingBox computeBoundingBox(const Pattern &pattern) {
    double minX = std::numeric_limits<double>::max();
    double minY = std::numeric_limits<double>::max();
    double maxX = std::numeric_limits<double>::lowest();
    double maxY = std::numeric_limits<double>::lowest();

    for (const auto &primitive : pattern.primitives) {
        expandForPrimitive(primitive, minX, minY, maxX, maxY);
    }

    if (pattern.primitives.empty()) {
        return {0.0, 0.0, 0.0, 0.0};
    }
    return {minX, minY, maxX, maxY};
}

bool patternRequiresTiling(const Pattern &pattern) {
    const BoundingBox bbox = computeBoundingBox(pattern);
    const double width = bbox.maxXMm - bbox.minXMm;
    const double height = bbox.maxYMm - bbox.minYMm;
    // A real speckle field is discrete dots, so its bounding box is always
    // inset from the specimen edge by up to the speckle spacing -- there can
    // be no ink beyond the outermost dot. Requiring the extent to reach the
    // specimen edge to within a float epsilon therefore false-positives on
    // every physically-applied field, firing the periodicity warning on
    // patterns that in fact cover the specimen in a single application. Use a
    // physical margin instead: the field only genuinely needs tiling if it
    // leaves an uncovered strip wider than one target speckle on either axis.
    // Fall back to the float epsilon when targetSpeckleSizeMm is unset (0), so
    // a degenerate pattern still isn't flagged on floating-point noise alone.
    const double margin = std::max(pattern.params.targetSpeckleSizeMm, kExtentEpsilonMm);
    return width < pattern.params.specimenWidthMm - margin ||
           height < pattern.params.specimenHeightMm - margin;
}

std::vector<ConstraintViolation> checkMinimumFeatureSize(const Pattern &pattern,
                                                          const ManufacturingConstraints &constraints) {
    std::vector<ConstraintViolation> violations;
    if (constraints.minFeatureSizeMm <= 0.0) {
        return violations;
    }

    for (std::size_t i = 0; i < pattern.primitives.size(); ++i) {
        const double size = featureSizeMm(pattern.primitives[i]);
        if (size < constraints.minFeatureSizeMm) {
            violations.push_back(
                {i, "feature size " + std::to_string(size) + "mm is below minimum " +
                        std::to_string(constraints.minFeatureSizeMm) + "mm"});
        }
    }
    return violations;
}

Pattern applyBleedCompensation(const Pattern &pattern, const ManufacturingConstraints &constraints) {
    if (constraints.bleedCompensationMm <= 0.0) {
        return pattern;
    }

    const bool hasPolygon = std::any_of(pattern.primitives.begin(), pattern.primitives.end(),
                                         [](const Primitive &p) { return p.shape == PrimitiveShape::Polygon; });
    if (hasPolygon) {
        throw std::runtime_error(
            "applyBleedCompensation: pattern contains polygon primitive(s); true polygon "
            "offsetting isn't implemented, refusing to approximate on fabrication geometry");
    }

    Pattern result = pattern;
    for (auto &primitive : result.primitives) {
        primitive.radiusXMm = std::max(0.0, primitive.radiusXMm - constraints.bleedCompensationMm);
        primitive.radiusYMm = std::max(0.0, primitive.radiusYMm - constraints.bleedCompensationMm);
        if (primitive.holeRadiusMm > 0.0) {
            // Ink spreads into the hole too, so the hole is drawn larger.
            primitive.holeRadiusMm = std::min(primitive.radiusXMm, primitive.holeRadiusMm + constraints.bleedCompensationMm);
        }
    }
    return result;
}

std::vector<BridgingViolation> checkStencilBridging(const Pattern &pattern,
                                                     const ManufacturingConstraints &constraints) {
    std::vector<BridgingViolation> violations;
    if (constraints.minBridgeWidthMm <= 0.0) {
        return violations;
    }

    const auto &primitives = pattern.primitives;
    // Only those near enough: by cells as wide as the farthest two could stand apart and still be too close.
    double widest = 0.0;
    for (const Primitive &one : primitives) {
        widest = std::max({widest, effectiveRadiusToward(one, 1.0, 0.0), effectiveRadiusToward(one, 0.0, 1.0)});
    }
    const double cell = std::max(2.0 * widest + constraints.minBridgeWidthMm, 1e-6);
    std::map<std::pair<long long, long long>, std::vector<std::size_t>> cells;
    const auto cellOf = [cell](double x, double y) {
        return std::pair{static_cast<long long>(std::floor(x / cell)), static_cast<long long>(std::floor(y / cell))};
    };
    for (std::size_t i = 0; i < primitives.size(); ++i) {
        const auto [x, y] = effectiveCenter(primitives[i]);
        cells[cellOf(x, y)].push_back(i);
    }
    for (std::size_t i = 0; i < primitives.size(); ++i) {
        const auto [cxi, cyi] = effectiveCenter(primitives[i]);
        const auto [column, row] = cellOf(cxi, cyi);
        std::vector<std::size_t> near;
        for (long long r = row - 1; r <= row + 1; ++r) {
            for (long long c = column - 1; c <= column + 1; ++c) {
                if (const auto found = cells.find({c, r}); found != cells.end()) {
                    std::copy_if(found->second.begin(), found->second.end(), std::back_inserter(near),
                                 [i](std::size_t j) { return j > i; });
                }
            }
        }
        std::sort(near.begin(), near.end());
        for (const std::size_t j : near) {
            const auto [cxj, cyj] = effectiveCenter(primitives[j]);
            const double dx = cxj - cxi;
            const double dy = cyj - cyi;
            const double centerDist = std::hypot(dx, dy);

            double gap;
            if (centerDist < 1e-12) {
                // Coincident centers: treat as fully overlapping.
                gap = -std::max(effectiveRadiusToward(primitives[i], 1.0, 0.0),
                                 effectiveRadiusToward(primitives[j], 1.0, 0.0));
            } else {
                const double ux = dx / centerDist;
                const double uy = dy / centerDist;
                const double ri = effectiveRadiusToward(primitives[i], ux, uy);
                const double rj = effectiveRadiusToward(primitives[j], -ux, -uy);
                gap = centerDist - ri - rj;
            }

            if (gap < constraints.minBridgeWidthMm) {
                violations.push_back({i, j, gap,
                                       "gap " + std::to_string(gap) + "mm between primitives " + std::to_string(i) +
                                           " and " + std::to_string(j) + " is below minimum bridge width " +
                                           std::to_string(constraints.minBridgeWidthMm) + "mm"});
            }
        }
    }
    return violations;
}

ConstraintReport evaluateConstraints(const Pattern &pattern, const ManufacturingConstraints &constraints) {
    ConstraintReport report;
    report.patternRequiresTiling = patternRequiresTiling(pattern);
    report.minimumFeatureSizeViolations = checkMinimumFeatureSize(pattern, constraints);
    report.bridgingViolations = checkStencilBridging(pattern, constraints);
    return report;
}

} // namespace patternfab
