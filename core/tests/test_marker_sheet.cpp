// Code marker sheets (patternfab/MarkerSheet.h).
//
// The printed picture is what matters, so it is read back from the PNG, cell by
// cell. What the cells of a number should be is stated here apart from the
// table, from OpenCV's own drawing of it; and on 2026-12-24 a sheet of all 250
// was read with OpenCV's detector, every number where it should be.

#include <patternfab/MarkerSheet.h>

#include <QImage>
#include <QTemporaryDir>

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

int failures = 0;

void check(bool ok, const std::string &what) {
    std::cout << (ok ? "PASS  " : "FAIL  ") << what << "\n";
    failures += !ok;
}

std::string refusal(int first, int count, double side) {
    try {
        patternfab::designMarkerSheet(first, count, side);
    } catch (const std::runtime_error &e) {
        return e.what();
    }
    return {};
}

} // namespace

int main() {
    using namespace patternfab;
    QTemporaryDir dir;
    {
        const MarkerSheet sheet = designMarkerSheet(3, 5, 24.0);
        const std::string stem = writeMarkerSheet(sheet, dir.path().toStdString(), 254.0); // 10 px to the mm
        check(stem.find("markers-3-to-7-24mm") != std::string::npos, "the files are named for what is on them");
        const QImage png(QString::fromStdString(stem + ".png"));
        check(std::abs(png.width() - sheet.widthMm() * 10) < 2 && std::abs(png.height() - sheet.heightMm() * 10) < 2,
              "drawn at actual size");
        // rows of 3 and 7 from the top, 1 for white: OpenCV's drawing
        const struct { int number; const char *cells; } known[] = {{3, "1001100101000110"}, {7, "1100010011110010"}};
        for (const auto &k : known) {
            const int i = k.number - sheet.first;
            const double left = (i % sheet.columns) * sheet.pitchXMm() + 1.75 * sheet.cellMm();
            const double top = (i / sheet.columns) * sheet.pitchYMm() + 1.5 * sheet.cellMm();
            const auto light = [&](double column, double row) {
                return qGray(png.pixel(int((left + column * sheet.cellMm()) * 10), int((top + row * sheet.cellMm()) * 10))) > 128;
            };
            bool right = true, framed = true, bordered = true;
            for (int n = 0; n < 16; ++n) {
                right = right && light(n % 4 + 1.5, n / 4 + 1.5) == (k.cells[n] == '1');
            }
            for (int n = 0; n < 6; ++n) {
                framed = framed && !light(n + 0.5, 0.5) && !light(n + 0.5, 5.5) && !light(0.5, n + 0.5) && !light(5.5, n + 0.5);
                // the whole white border, close to its outer edge
                bordered = bordered && light(n + 0.5, -0.9) && light(n + 0.5, 6.9) && light(-0.9, n + 0.5) && light(6.9, n + 0.5);
            }
            check(right, "marker " + std::to_string(k.number) + " has its own cells");
            check(framed && bordered, "and a black frame in a white border of one cell");
        }
    }
    {
        // no hair of white where two black cells meet
        const MarkerSheet sheet = designMarkerSheet(0, 1, 20.0);
        const std::string stem = writeMarkerSheet(sheet, dir.path().toStdString(), 200.0);
        const QImage png(QString::fromStdString(stem + ".png"));
        const double c = sheet.cellMm(), k = 200.0 / 25.4;
        int lightest = 0;
        for (double x = 1.75 * c + 0.1; x < 7.75 * c - 0.2; x += 0.05) {
            lightest = std::max(lightest, qGray(png.pixel(int(x * k), int(2.0 * c * k))));
        }
        check(lightest < 40, "the black frame is unbroken, its lightest point " + std::to_string(lightest));
    }
    check(designMarkerSheet(0, 250, 10).count == 250, "all 250 make a sheet");
    check(designMarkerSheet(249, 1, 10).rows == 1, "and so does the last alone");
    check(refusal(240, 11, 10).find("0 to 249") != std::string::npos, "numbers past 249 are refused, saying which there are");
    check(!refusal(-1, 2, 10).empty() && !refusal(0, 0, 10).empty() && !refusal(0, 4, 0).empty(),
          "and so are a number below 0, no markers and no size");

    const MarkerSheet sheet = designMarkerSheet(0, 4, 20);
    check(describeMarkerSheet(sheet, 2000, 1000).find("too small") != std::string::npos, "10 px in the picture is said to be too small");
    check(describeMarkerSheet(sheet, 1000, 1000).find("readable, but small") != std::string::npos, "20 px to be small");
    check(describeMarkerSheet(sheet, 500, 1000).find("large enough") != std::string::npos, "40 px to be enough");
    check(describeMarkerSheet(sheet, 0, 0).find("px") == std::string::npos, "and nothing in pixels without a camera");
    std::cout << failures << " failure(s)\n";
    return failures == 0 ? 0 : 1;
}
