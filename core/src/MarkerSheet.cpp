#include "patternfab/MarkerSheet.h"

#include "Lettering.h"

#include "patternfab/DxfExport.h"
#include "patternfab/PngExport.h"
#include "patternfab/SvgExport.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <stdexcept>

namespace patternfab {

namespace {

// ArUco's 4 x 4 markers as OpenCV numbers them (DICT_4X4_250): sixteen cells row
// by row from the top left, the highest bit first, 1 for white.
constexpr std::uint16_t kMarkers[250] = {
    0xB532, 0x0F9A, 0x332D, 0x9946, 0x549E, 0x79CD, 0x9E2E, 0xC4F2, 0xFEDA, 0xCF56,
    0xF991, 0x11A7, 0x0EB7, 0x2A0F, 0x24B1, 0x263E, 0x4665, 0x6600, 0x6C5E, 0x76AF,
    0x868B, 0xB02B, 0xCCD5, 0xDD82, 0xFE47, 0x9471, 0xACE4, 0xA554, 0x2123, 0x346F,
    0x4415, 0x57B2, 0x9ECF, 0xF0CB, 0x08AE, 0x0929, 0x1875, 0x04FF, 0x0DF6, 0x1C5A,
    0x1718, 0x2A28, 0x328C, 0x38B2, 0x24E8, 0x2EEB, 0x2D3F, 0x4B64, 0x502E, 0x5013,
    0x5194, 0x5568, 0x5D41, 0x5F97, 0x6801, 0x6867, 0x6124, 0x61E9, 0x6B12, 0x6FE5,
    0x67DF, 0x7E1B, 0x80A0, 0x8344, 0x8BA2, 0x937A, 0x846C, 0x852A, 0x859C, 0x9C89,
    0x9FA1, 0xBB7C, 0xBC04, 0xB65B, 0xBFC8, 0xB7AB, 0xCA1F, 0xC962, 0xD958, 0xD3D5,
    0xCC98, 0xC7A0, 0xC537, 0xE95D, 0xF925, 0xFBBB, 0xEE2A, 0xF74D, 0x3575, 0x8AAD,
    0x7617, 0x0ACF, 0x064B, 0x2DC1, 0x49D8, 0x43F4, 0x4F36, 0x4FD3, 0x69E4, 0x70C7,
    0x7A6E, 0xB4EA, 0xED4F, 0xFCE7, 0xFEA6, 0x0025, 0x0043, 0x0A88, 0x0A86, 0x026F,
    0x001C, 0x0097, 0x0837, 0x0A31, 0x09C6, 0x0B01, 0x09FB, 0x0B58, 0x1082, 0x182D,
    0x1078, 0x1073, 0x1274, 0x12B1, 0x1AF9, 0x1306, 0x0C0E, 0x0CF1, 0x0433, 0x0C9F,
    0x0EF2, 0x0EFD, 0x074C, 0x0FA4, 0x072F, 0x05B5, 0x0F91, 0x07DB, 0x1EE4, 0x1439,
    0x1D80, 0x15C8, 0x1F8B, 0x15BA, 0x1DB1, 0x2080, 0x28E9, 0x22A2, 0x2853, 0x2AF0,
    0x22F7, 0x2940, 0x2146, 0x29B9, 0x2B9C, 0x2BB2, 0x38CA, 0x382E, 0x3007, 0x38E7,
    0x3A49, 0x3A65, 0x325D, 0x3B88, 0x391D, 0x3BD3, 0x2647, 0x2780, 0x2FAA, 0x2D14,
    0x25DE, 0x2553, 0x2F77, 0x3448, 0x3CA8, 0x3C41, 0x340D, 0x34FB, 0x369A, 0x3DE0,
    0x356A, 0x3D09, 0x3DED, 0x3FC4, 0x3F6C, 0x37CE, 0x3D5C, 0x3D76, 0x37B0, 0x3F17,
    0x3FFF, 0x48E5, 0x4268, 0x4A2D, 0x4160, 0x4951, 0x41DD, 0x4BDF, 0x584F, 0x5A48,
    0x5816, 0x505D, 0x5AFA, 0x5AB5, 0x5123, 0x5B8A, 0x5919, 0x5135, 0x4C69, 0x46C1,
    0x4E0B, 0x445F, 0x4E59, 0x4D83, 0x4D7D, 0x47D8, 0x4773, 0x5C85, 0x5E44, 0x562B,
    0x5CBB, 0x55C3, 0x5F6E, 0x5FEB, 0x5D12, 0x555E, 0x6270, 0x6215, 0x61C2, 0x6B20,
    0x6345, 0x6B5C, 0x6B5B, 0x780C, 0x7ACF, 0x787F, 0x7980, 0x71E5, 0x7174, 0x79B6,
    0x71D3, 0x7B33, 0x646A, 0x66A8, 0x6EA7, 0x6E91, 0x6522, 0x6DCB, 0x678D, 0x6D31};

// To a tenth: these are for reading, not for making.
std::string rounded(double mm) { return plain(std::round(mm * 10.0) / 10.0); }

} // namespace

MarkerSheet designMarkerSheet(int first, int count, double sideMm) {
    if (!(sideMm > 0.0) || !std::isfinite(sideMm)) {
        throw std::runtime_error("A marker must be more than 0 mm wide.");
    }
    if (count < 1) {
        throw std::runtime_error("A sheet needs at least one marker.");
    }
    if (first < 0 || first > 249 || count > 250 - first) {
        throw std::runtime_error("Markers are numbered from 0 to 249, so there are not that many from there on.");
    }
    MarkerSheet sheet;
    sheet.first = first;
    sheet.count = count;
    sheet.sideMm = sideMm;
    // About as wide as an upright page: 3 across for 12.
    sheet.columns = std::max(1, static_cast<int>(std::lround(std::sqrt(count * 0.75))));
    sheet.rows = (count + sheet.columns - 1) / sheet.columns;
    return sheet;
}

bool markerCellIsWhite(int number, int column, int row) {
    return (kMarkers[number] >> (15 - (4 * row + column))) & 1;
}

Pattern markerSheetPattern(const MarkerSheet &sheet) {
    const double c = sheet.cellMm();
    Pattern pattern;
    pattern.params.specimenWidthMm = sheet.widthMm();
    pattern.params.specimenHeightMm = sheet.heightMm();
    pattern.params.targetSpeckleSizeMm = c;
    std::vector<Primitive> &out = pattern.primitives;

    for (int i = 0; i < sheet.count; ++i) {
        const int number = sheet.first + i;
        const double left = (i % sheet.columns) * sheet.pitchXMm() + 1.75 * c;
        const double top = (i / sheet.columns) * sheet.pitchYMm() + 1.5 * c;
        const auto black = [&](int column, int row) {
            const bool border = column == 0 || row == 0 || column == 5 || row == 5;
            return border || !markerCellIsWhite(number, column - 1, row - 1);
        };
        // ⚑ Every run of black cells, across AND down, so neighbors overlap.
        // Laid edge to edge, a printer or a viewer leaves a hair of white
        // between two squares that should be one.
        const auto run = [&](int column, int row, int wide, int high) {
            out.push_back(box(left + (column + wide / 2.0) * c, top + (row + high / 2.0) * c, wide * c, high * c));
        };
        for (int row = 0; row < 6; ++row) {
            for (int column = 0; column < 6;) {
                int end = column;
                while (end < 6 && black(end, row)) {
                    ++end;
                }
                if (end > column) {
                    run(column, row, end - column, 1);
                }
                column = end + 1;
            }
        }
        for (int column = 0; column < 6; ++column) {
            for (int row = 0; row < 6;) {
                int end = row;
                while (end < 6 && black(column, end)) {
                    ++end;
                }
                if (end > row + 1) {
                    run(column, row, 1, end - row);
                }
                row = end + 1;
            }
        }
        // Its number, for people, clear of the white border.
        Lettering(out, 0.8 * c, false).write(std::to_string(number), left + 3.0 * c, top + 7.6 * c);
    }
    return pattern;
}

std::string writeMarkerSheet(const MarkerSheet &sheet, const std::string &folder, double dpi) {
    namespace fs = std::filesystem;
    std::error_code failed;
    fs::create_directories(folder, failed);
    if (failed) {
        throw std::runtime_error("could not make the folder " + folder + ": " + failed.message());
    }
    const std::string stem = (fs::path(folder) / ("markers-" + std::to_string(sheet.first) + "-to-" +
                                                  std::to_string(sheet.first + sheet.count - 1) + "-" +
                                                  plain(sheet.sideMm) + "mm"))
                                 .string();
    const Pattern pattern = markerSheetPattern(sheet);
    exportPatternToSvg(pattern, stem + ".svg");
    exportPatternToDxf(pattern, stem + ".dxf");
    exportPatternToPng(pattern, stem + ".png", dpi);
    return stem;
}

std::string describeMarkerSheet(const MarkerSheet &sheet, double pictureMm, int imageWidthPx) {
    std::ostringstream text;
    text << sheet.count << (sheet.count == 1 ? " marker" : " markers") << " on " << rounded(sheet.widthMm()) << " x "
         << rounded(sheet.heightMm()) << " mm, each black square " << plain(sheet.sideMm) << " mm wide.\n";
    if (pictureMm > 0.0 && imageWidthPx > 0) {
        const double px = sheet.sideMm / pictureMm * imageWidthPx;
        text << "In a picture " << imageWidthPx << " px wide showing " << plain(pictureMm) << " mm, a marker is "
             << std::lround(px) << " px wide";
        // SurView aligned its test pictures on markers of 30 px, and refuses
        // those too small to hold a subset, below about 12.
        text << (px < 12.0   ? ": too small to be used. Make them larger.\n"
                 : px < 30.0 ? ": readable, but small. Aim for 30 px or more.\n"
                             : ", which is large enough.\n");
    }
    text << "Print them at actual size, matte. Cut them out with a white border of at least " << rounded(sheet.cellMm())
         << " mm: without it they cannot be read. Fix them, flat and at about the specimen's own distance from the camera, on "
            "something that does not move, one toward each corner of the picture. Use each number only once in a "
            "picture.\n";
    return text.str();
}

} // namespace patternfab
