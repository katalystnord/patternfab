#include "patternfab/UncertaintyEngine.h"

#include "IntegralImage.h"

#include "PrimitiveDrawing.h"

#include <QColor>
#include <QImage>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace patternfab {

namespace {

// What the camera would see, and what the sensor would add to it: the two
// gradient-energy fields and the noise variance, per pixel. Shared by both
// entry points so the confidence map and the noise floor cannot come to
// disagree about the same rendering.
struct RenderedFields {
    int widthPx = 0;
    int heightPx = 0;
    std::vector<double> gxSquared;
    std::vector<double> gySquared;
    std::vector<double> noiseVariance;
    std::vector<double> intensity;
};

// Blurred by a Gaussian, both ways, the edge going on as it ends.
void blur(std::vector<double> &image, int width, int height, double sigma) {
    const int reach = static_cast<int>(std::ceil(3.0 * sigma));
    std::vector<double> weights;
    double all = 0.0;
    for (int k = -reach; k <= reach; ++k) {
        weights.push_back(std::exp(-0.5 * k * k / (sigma * sigma)));
        all += weights.back();
    }
    std::vector<double> once(image.size());
    const auto pass = [&](const std::vector<double> &from, std::vector<double> &to, int dx, int dy) {
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                double sum = 0.0;
                for (int k = -reach; k <= reach; ++k) {
                    const int px = std::clamp(x + k * dx, 0, width - 1), py = std::clamp(y + k * dy, 0, height - 1);
                    sum += weights[static_cast<std::size_t>(k + reach)] * from[static_cast<std::size_t>(py) * width + px];
                }
                to[static_cast<std::size_t>(y) * width + x] = sum / all;
            }
        }
    };
    pass(image, once, 1, 0);
    pass(once, image, 0, 1);
}

RenderedFields renderFields(const Pattern &pattern, const SensorNoiseProfile &noiseProfile,
                            const ImagingConditions &conditions = {}) {
    const double widthMm = pattern.params.specimenWidthMm;
    const double heightMm = pattern.params.specimenHeightMm;
    const double pxPerMm = pattern.params.imagingResolutionPxPerMm;
    if (widthMm <= 0.0 || heightMm <= 0.0 || pxPerMm <= 0.0) {
        throw std::runtime_error(
            "computeUncertaintyMap: specimen dimensions and imagingResolutionPxPerMm must be positive");
    }

    const int widthPx = static_cast<int>(std::llround(widthMm * pxPerMm));
    const int heightPx = static_cast<int>(std::llround(heightMm * pxPerMm));
    if (widthPx < 2 || heightPx < 2) {
        throw std::runtime_error("computeUncertaintyMap: imagingResolutionPxPerMm too low for specimen size");
    }

    QImage image(widthPx, heightPx, QImage::Format_RGB32);
    image.fill(Qt::white); // matches PNG export's convention: black ink on white
    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(pxPerMm, pxPerMm);
        detail::drawPrimitivesMm(painter, pattern.primitives);
        painter.end();
    }

    RenderedFields fields;
    fields.widthPx = widthPx;
    fields.heightPx = heightPx;
    const std::size_t count = static_cast<std::size_t>(widthPx) * heightPx;
    fields.gxSquared.resize(count);
    fields.gySquared.resize(count);
    fields.noiseVariance.resize(count);
    fields.intensity.resize(count);

    // Black and white as the camera sees them: the middle of its range, and so much to either side.
    std::vector<double> seen(count);
    for (int y = 0; y < heightPx; ++y) {
        const auto *row = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < widthPx; ++x) {
            seen[static_cast<std::size_t>(y) * widthPx + x] = 0.5 + conditions.contrast * (qGray(row[x]) / 255.0 - 0.5);
        }
    }
    if (conditions.blurPx > 0.0) {
        blur(seen, widthPx, heightPx, conditions.blurPx);
    }
    const auto intensityAt = [&](int x, int y) -> double {
        x = std::clamp(x, 0, widthPx - 1);
        y = std::clamp(y, 0, heightPx - 1);
        return seen[static_cast<std::size_t>(y) * widthPx + x];
    };

    for (int y = 0; y < heightPx; ++y) {
        for (int x = 0; x < widthPx; ++x) {
            // Central-difference gradient -- a reasonable v1; Sobel would
            // be smoother but adds complexity not needed yet.
            const double gx = (intensityAt(x + 1, y) - intensityAt(x - 1, y)) / 2.0;
            const double gy = (intensityAt(x, y + 1) - intensityAt(x, y - 1)) / 2.0;
            const double signal = intensityAt(x, y);

            const std::size_t index = static_cast<std::size_t>(y) * widthPx + x;
            fields.gxSquared[index] = gx * gx;
            fields.gySquared[index] = gy * gy;
            fields.noiseVariance[index] =
                std::max(1e-6, noiseProfile.S * signal + noiseProfile.O);
            fields.intensity[index] = signal;
        }
    }

    return fields;
}

} // namespace

UncertaintyMap computeUncertaintyMap(const Pattern &pattern, const SensorNoiseProfile &noiseProfile) {
    const RenderedFields fields = renderFields(pattern, noiseProfile);

    UncertaintyMap result;
    result.widthPx = fields.widthPx;
    result.heightPx = fields.heightPx;
    result.confidence.resize(fields.gxSquared.size(), 0.0);

    for (std::size_t i = 0; i < fields.gxSquared.size(); ++i) {
        const double gradientMagnitude =
            std::sqrt(fields.gxSquared[i] + fields.gySquared[i]);
        result.confidence[i] = gradientMagnitude / std::sqrt(fields.noiseVariance[i]);
    }

    return result;
}

double lowConfidenceFraction(const UncertaintyMap &map, double minConfidence) {
    if (map.confidence.empty()) {
        return 0.0;
    }
    const auto count = std::count_if(map.confidence.begin(), map.confidence.end(),
                                      [minConfidence](double c) { return c < minConfidence; });
    return static_cast<double>(count) / static_cast<double>(map.confidence.size());
}

NoiseFloorMap computeNoiseFloorMap(const Pattern &pattern,
                                   const SensorNoiseProfile &noiseProfile,
                                   int subsetRadiusPx, const ImagingConditions &conditions) {
    if (subsetRadiusPx <= 0) {
        throw std::runtime_error("computeNoiseFloorMap: subsetRadiusPx must be positive");
    }

    const RenderedFields fields = renderFields(pattern, noiseProfile, conditions);
    const int w = fields.widthPx;
    const int h = fields.heightPx;

    const std::vector<double> gxIntegral = integralImage(fields.gxSquared, w, h);
    const std::vector<double> gyIntegral = integralImage(fields.gySquared, w, h);
    const std::vector<double> noiseIntegral = integralImage(fields.noiseVariance, w, h);

    NoiseFloorMap map;
    map.widthPx = w;
    map.heightPx = h;
    map.subsetRadiusPx = subsetRadiusPx;
    map.sigmaPx.assign(static_cast<std::size_t>(w) * h,
                       std::numeric_limits<double>::quiet_NaN());

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            // A subset that would run off the image is not a subset the
            // correlation could place, so no floor is established there. Left
            // as not-a-number rather than computed over a clipped window, which
            // would quietly report a different subset's figure.
            if (x - subsetRadiusPx < 0 || y - subsetRadiusPx < 0
                || x + subsetRadiusPx >= w || y + subsetRadiusPx >= h) {
                continue;
            }

            const int x0 = x - subsetRadiusPx;
            const int y0 = y - subsetRadiusPx;
            const int x1 = x + subsetRadiusPx;
            const int y1 = y + subsetRadiusPx;

            const double sumGx = boxSum(gxIntegral, w, x0, y0, x1, y1);
            const double sumGy = boxSum(gyIntegral, w, x0, y0, x1, y1);

            // ⚑ The WORSE axis. A pattern of bars has enormous energy across
            // them and none along them, and it cannot measure the direction it
            // has no structure in. Taking the gradient magnitude instead, as
            // the confidence map does, rates exactly that pattern as excellent.
            const double weakest = std::min(sumGx, sumGy);
            if (!(weakest > 0.0)) {
                continue;   // nothing to measure here, and nothing to report
            }

            // The subset's mean noise variance. The standard formula assumes
            // homogeneous noise; this sensor model makes it depend on
            // intensity, so the subset's mean is what stands in for it.
            const int side = 2 * subsetRadiusPx + 1;
            const double pixels = static_cast<double>(side) * side;
            const double meanVariance = boxSum(noiseIntegral, w, x0, y0, x1, y1) / pixels;

            map.sigmaPx[static_cast<std::size_t>(y) * w + x] =
                std::sqrt(2.0 * meanVariance / weakest);
        }
    }

    return map;
}

NoiseFloorSummary summariseNoiseFloor(const NoiseFloorMap &map) {
    NoiseFloorSummary summary;
    summary.totalCount = static_cast<int>(map.sigmaPx.size());

    std::vector<double> established;
    established.reserve(map.sigmaPx.size());
    for (double sigma : map.sigmaPx) {
        if (!std::isnan(sigma)) {
            established.push_back(sigma);
        }
    }

    summary.establishedCount = static_cast<int>(established.size());
    if (established.empty()) {
        return summary;
    }

    std::sort(established.begin(), established.end());
    summary.bestPx = established.front();
    summary.worstPx = established.back();

    // ⚑ The value 95 per cent of established points beat, not the maximum. One
    // subset over a blank corner is not the pattern's figure, and letting it be
    // one is a mistake this project has already made once, in SurView, on a
    // measured field rather than a designed one.
    const std::size_t index = static_cast<std::size_t>(
        std::llround(0.95 * static_cast<double>(established.size() - 1)));
    summary.typicalPx = established[index];
    return summary;
}

std::string describeNoiseFloor(const NoiseFloorMap &map, const NoiseFloorSummary &summary) {
    const auto number = [](double value, int digits) {
        std::ostringstream out;
        out << std::setprecision(digits) << value;
        return out.str();
    };

    std::ostringstream text;
    text << "Displacement noise floor at a " << map.subsetRadiusPx
         << " px subset radius (DIC's sigma; lower is better, unlike the "
            "confidence map).\n";

    if (summary.establishedCount == 0) {
        // ⚑ Never a blank. Nothing established is a VERDICT on the pattern, not
        // an absent result, and without the reason attached it reads as a
        // broken tool instead.
        text << "\nNone established anywhere. This pattern has no intensity "
                "gradient in one of the two directions, so it cannot resolve "
                "displacement in that direction at all, however strong it looks "
                "in the other.\n";
        return text.str();
    }

    const double share = 100.0 * static_cast<double>(summary.establishedCount)
                         / static_cast<double>(summary.totalCount);

    text << "\n  " << number(summary.bestPx, 3) << " to "
         << number(summary.typicalPx, 3) << " px for 95% of the points where a "
         << "whole subset fits\n"
         << "  established over " << number(share, 3) << "% of the specimen ("
         << summary.establishedCount << " of " << summary.totalCount << ")\n";

    // ⚑ Stated as a bound every time it is shown, not once in documentation.
    text << "\nAn upper bound, not a prediction: this is an ideal rendering, and "
            "real ink on a real substrate photographed slightly out of focus "
            "will do worse. Measure the fabricated pattern and the difference "
            "is the fabrication and imaging penalty.\n";

    return text.str();
}

} // namespace patternfab
