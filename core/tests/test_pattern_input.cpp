// ⚑ TWO SURVIVORS IN RasterInput.cpp ARE LEFT STANDING (2026-09-11): the two
// pixel loops widened to "<=", which read one row and one column past the end
// of the decoded image. That is undefined behaviour rather than an assertion -
// what comes back is whatever sits beyond the buffer, and a pattern built from
// it need not differ in any way a case could state.

#include "temp_path.h"

#include <patternfab/RasterInput.h>
#include <patternfab/VectorInput.h>

#include <vtkImageData.h>
#include <vtkNew.h>
#include <vtkPNGWriter.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace {

int failures = 0;

void check(bool condition, const std::string &message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << std::endl;
        ++failures;
    }
}

void testVectorInput() {
    const std::string path = "test_pattern.json";
    std::ofstream file(path);
    file << R"({
        "physicalParameters": {
            "specimenWidthMm": 100.0,
            "specimenHeightMm": 100.0,
            "imagingResolutionPxPerMm": 40.0,
            "targetSpeckleSizeMm": 0.5
        },
        "primitives": [
            { "shape": "circle", "centerXMm": 12.3, "centerYMm": 45.6, "radiusMm": 0.25 },
            { "shape": "ellipse", "centerXMm": 1.0, "centerYMm": 2.0, "radiusXMm": 0.3, "radiusYMm": 0.2 },
            { "shape": "polygon", "verticesMm": [[0,0],[1,0],[1,1]] }
        ]
    })";
    file.close();

    const patternfab::Pattern pattern = patternfab::loadPatternFromVectorFile(path);

    check(pattern.params.specimenWidthMm == 100.0, "specimenWidthMm parsed");
    check(pattern.params.imagingResolutionPxPerMm == 40.0, "imagingResolutionPxPerMm parsed");
    check(pattern.primitives.size() == 3, "three primitives parsed");
    check(pattern.primitives[0].shape == patternfab::PrimitiveShape::Circle, "primitive 0 is circle");
    check(pattern.primitives[0].radiusXMm == 0.25, "circle radius parsed");
    check(pattern.primitives[1].shape == patternfab::PrimitiveShape::Ellipse, "primitive 1 is ellipse");
    check(pattern.primitives[2].shape == patternfab::PrimitiveShape::Polygon, "primitive 2 is polygon");
    check(pattern.primitives[2].verticesMm.size() == 3, "polygon has three vertices");
}

void drawFilledCircle(vtkImageData *image, int cx, int cy, int radiusPx) {
    for (int y = cy - radiusPx; y <= cy + radiusPx; ++y) {
        for (int x = cx - radiusPx; x <= cx + radiusPx; ++x) {
            const double dx = x - cx;
            const double dy = y - cy;
            if (dx * dx + dy * dy <= radiusPx * radiusPx) {
                image->SetScalarComponentFromDouble(x, y, 0, 0, 0.0); // black = ink
            }
        }
    }
}

void testRasterInput() {
    const int width = 200;
    const int height = 200;
    const int radiusPx = 10;

    vtkNew<vtkImageData> image;
    image->SetDimensions(width, height, 1);
    image->AllocateScalars(VTK_UNSIGNED_CHAR, 1);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            image->SetScalarComponentFromDouble(x, y, 0, 0, 255.0); // white background
        }
    }
    drawFilledCircle(image, 50, 50, radiusPx);
    drawFilledCircle(image, 150, 120, radiusPx);

    const std::string path = "test_pattern_input.png";
    vtkNew<vtkPNGWriter> writer;
    writer->SetFileName(path.c_str());
    writer->SetInputData(image);
    writer->Write();

    patternfab::PhysicalParameters params;
    params.specimenWidthMm = 5.0;
    params.specimenHeightMm = 5.0;
    params.imagingResolutionPxPerMm = 40.0; // width/height px at 40 px/mm -> 5mm
    params.targetSpeckleSizeMm = 0.5;

    const patternfab::Pattern pattern = patternfab::loadPatternFromRasterFile(path, params);

    check(pattern.primitives.size() == 2, "two blobs detected");
    if (pattern.primitives.size() == 2) {
        const double expectedRadiusMm = radiusPx / params.imagingResolutionPxPerMm;
        for (const auto &primitive : pattern.primitives) {
            check(std::abs(primitive.radiusXMm - expectedRadiusMm) < 0.02,
                  "blob radius close to expected (" + std::to_string(primitive.radiusXMm) + " vs " +
                      std::to_string(expectedRadiusMm) + ")");
        }
    }
}

} // namespace


// Which reader a file gets, and what it is told when it gets none.
//
// ⚑ THE TWO REFUSALS MEAN DIFFERENT THINGS TO A USER. "Unsupported raster
// format" says bring a different file; "Failed to read" says this file, in a
// format we do support, could not be opened. Getting them the wrong way round
// sends someone to convert a perfectly good TIFF, or to hunt a corrupt file
// that was never supported in the first place.
//
// The dispatch is three comparisons and an OR, and all three carried survivors:
// an extension test inverted sends every OTHER format to the TIFF reader, and
// an AND in place of the OR sends .tif itself to the unsupported branch. None
// of this needs a real TIFF on disk - a path that does not exist is enough,
// because the question is which branch the EXTENSION chose, and the two
// branches say different things.
void a_file_is_offered_to_the_reader_its_extension_names() {
    const auto refusalFor = [](const std::string &path) {
        patternfab::PhysicalParameters params;
        params.specimenWidthMm = 10.0;
        params.specimenHeightMm = 10.0;
        params.imagingResolutionPxPerMm = 20.0;
        try {
            patternfab::loadPatternFromRasterFile(path, params);
        } catch (const std::runtime_error &error) {
            return std::string(error.what());
        }
        return std::string();
    };

    // Formats we do support: missing from disk, so they fail - but at the
    // READING stage, having been given a reader.
    for (const std::string &name : {tempPath("patternfab_absent.tif"),
                             tempPath("patternfab_absent.tiff"),
                             tempPath("patternfab_absent.png")}) {
        const std::string said = refusalFor(name);
        check(said.find("Failed to read") != std::string::npos,
              std::string("a supported format was turned away as unsupported: ")
                  + name + " -> " + said);
    }

    // A file that IS there but is not what its extension says.
    //
    // ⚑ Negative-checked 2026-10-01 and it does NOT go red here: with the
    // CanReadFile guard in RasterInput.cpp removed, VTK 9.5 fails its own
    // pipeline on both this file and the missing ones above, so every case in
    // this function passes either way on the development machine. The guard
    // exists for VTK 9.1 (ubuntu-latest, CI), whose PNG reader hands back a
    // one-pixel image instead of failing, and CI is the only place these cases
    // can see it. Whether 9.1 behaves the same for a bad signature as for a
    // missing file is not verified; this case is here to find out.
    {
        const std::string fake = tempPath("patternfab_not_really.png");
        std::ofstream(fake) << "this is text, not a PNG\n";
        const std::string said = refusalFor(fake);
        std::remove(fake.c_str());
        check(said.find("Failed to read") != std::string::npos,
              "a file that is not the image its extension names was accepted: " + said);
    }

    // And one we do not: turned away for what it is, before any reader is
    // asked to open it.
    const std::string said = refusalFor(tempPath("patternfab_absent.jpg"));
    check(said.find("Unsupported raster format") != std::string::npos,
          "an unsupported format was not named as such: " + said);
}

int main() {
    testVectorInput();
    testRasterInput();
    a_file_is_offered_to_the_reader_its_extension_names();

    if (failures == 0) {
        std::cout << "OK: all patternfab-core input tests passed" << std::endl;
        return EXIT_SUCCESS;
    }
    std::cerr << failures << " test(s) failed" << std::endl;
    return EXIT_FAILURE;
}
