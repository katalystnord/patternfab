#include "patternfab/VectorInput.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <fstream>
#include <stdexcept>

namespace patternfab {

namespace {

Primitive parsePrimitive(const nlohmann::json &j) {
    Primitive primitive;
    const std::string shape = j.at("shape").get<std::string>();

    if (shape == "circle") {
        primitive.shape = PrimitiveShape::Circle;
        primitive.centerXMm = j.at("centerXMm").get<double>();
        primitive.centerYMm = j.at("centerYMm").get<double>();
        primitive.radiusXMm = j.at("radiusMm").get<double>();
        primitive.radiusYMm = primitive.radiusXMm;
        primitive.holeRadiusMm = j.value("holeRadiusMm", 0.0);
        if (!(primitive.holeRadiusMm >= 0.0 && (primitive.holeRadiusMm == 0.0 || primitive.holeRadiusMm < primitive.radiusXMm))) {
            throw std::runtime_error("The hole of a circle must be smaller than the circle");
        }
    } else if (shape == "ellipse") {
        primitive.shape = PrimitiveShape::Ellipse;
        primitive.centerXMm = j.at("centerXMm").get<double>();
        primitive.centerYMm = j.at("centerYMm").get<double>();
        primitive.radiusXMm = j.at("radiusXMm").get<double>();
        primitive.radiusYMm = j.at("radiusYMm").get<double>();
    } else if (shape == "polygon") {
        primitive.shape = PrimitiveShape::Polygon;
        for (const auto &vertex : j.at("verticesMm")) {
            primitive.verticesMm.emplace_back(vertex.at(0).get<double>(), vertex.at(1).get<double>());
        }
    } else {
        throw std::runtime_error("Unrecognized primitive shape: " + shape);
    }

    return primitive;
}

} // namespace

Pattern loadPatternFromVectorFile(const std::string &path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Cannot open pattern file: " + path);
    }

    nlohmann::json j;
    file >> j;

    Pattern pattern;

    const auto &params = j.at("physicalParameters");
    pattern.params.specimenWidthMm = params.at("specimenWidthMm").get<double>();
    pattern.params.specimenHeightMm = params.at("specimenHeightMm").get<double>();
    pattern.params.imagingResolutionPxPerMm = params.at("imagingResolutionPxPerMm").get<double>();
    pattern.params.targetSpeckleSizeMm = params.at("targetSpeckleSizeMm").get<double>();

    if (j.contains("measurementGoal")) {
        const auto &g = j.at("measurementGoal");
        if (const int version = g.at("formatVersion").get<int>(); version != 1) {
            throw std::runtime_error("This pattern's measurement goal is of a newer kind (version " + std::to_string(version)
                                     + "). A newer PatternFab reads it");
        }
        MeasurementGoal goal;
        goal.smallestMovementMm = g.at("smallestMovementMm").get<double>();
        goal.subsetRadiusPx = g.at("subsetRadiusPx").get<int>();
        goal.promisedNoiseFloorPx = g.at("promisedNoiseFloorPx").get<double>();
        const auto &assumed = g.at("assumed");
        goal.noiseS = assumed.at("noiseS").get<double>();
        goal.noiseO = assumed.at("noiseO").get<double>();
        goal.conditions.contrast = assumed.at("contrast").get<double>();
        goal.conditions.blurPx = assumed.at("blurPx").get<double>();
        if (!(goal.smallestMovementMm > 0.0) || goal.subsetRadiusPx <= 0) {
            throw std::runtime_error("This pattern's measurement goal has no movement or no patch size");
        }
        pattern.goal = goal;
    }

    for (const auto &primitiveJson : j.at("primitives")) {
        pattern.primitives.push_back(parsePrimitive(primitiveJson));
    }

    return pattern;
}

void savePatternToVectorFile(const Pattern &pattern, const std::string &path) {
    // Millimeters to the tenth of a micrometer: finer is nobody's printer, and the file is long enough.
    const auto mm = [](double value) { return std::round(value * 1e4) / 1e4; };
    nlohmann::ordered_json j;
    j["physicalParameters"] = {{"specimenWidthMm", pattern.params.specimenWidthMm},
                               {"specimenHeightMm", pattern.params.specimenHeightMm},
                               {"imagingResolutionPxPerMm", pattern.params.imagingResolutionPxPerMm},
                               {"targetSpeckleSizeMm", pattern.params.targetSpeckleSizeMm}};
    if (const auto &goal = pattern.goal) {
        j["measurementGoal"] = {{"formatVersion", 1},
                                {"smallestMovementMm", goal->smallestMovementMm},
                                {"subsetRadiusPx", goal->subsetRadiusPx},
                                {"promisedNoiseFloorPx", goal->promisedNoiseFloorPx},
                                {"assumed",
                                 {{"noiseS", goal->noiseS},
                                  {"noiseO", goal->noiseO},
                                  {"contrast", goal->conditions.contrast},
                                  {"blurPx", goal->conditions.blurPx}}}};
    }
    auto &primitives = j["primitives"] = nlohmann::ordered_json::array();
    for (const Primitive &p : pattern.primitives) {
        nlohmann::ordered_json one;
        if (p.shape == PrimitiveShape::Polygon) {
            one["shape"] = "polygon";
            for (const auto &[x, y] : p.verticesMm) {
                one["verticesMm"].push_back({mm(x), mm(y)});
            }
        } else if (p.shape == PrimitiveShape::Ellipse) {
            one = {{"shape", "ellipse"}, {"centerXMm", mm(p.centerXMm)}, {"centerYMm", mm(p.centerYMm)},
                   {"radiusXMm", mm(p.radiusXMm)}, {"radiusYMm", mm(p.radiusYMm)}};
        } else {
            one = {{"shape", "circle"}, {"centerXMm", mm(p.centerXMm)}, {"centerYMm", mm(p.centerYMm)},
                   {"radiusMm", mm(p.radiusXMm)}};
            if (p.holeRadiusMm > 0.0) {
                one["holeRadiusMm"] = mm(p.holeRadiusMm);
            }
        }
        primitives.push_back(std::move(one));
    }
    std::ofstream file(path, std::ios::binary);
    file << j.dump() << "\n";
    file.close();
    if (!file) {
        throw std::runtime_error("Could not write " + path);
    }
}

} // namespace patternfab
