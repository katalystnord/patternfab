#pragma once

// Drawing the things that are read by a program: lettering whose strokes never
// touch, and plain boxes. Shared by the calibration board and the marker sheet.

#include "patternfab/Pattern.h"

#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace patternfab {

inline std::string sixDecimals(double value) {
    char text[64];
    std::snprintf(text, sizeof text, "%.6f", value);
    return text;
}

// As a person writes it: 110, 8.4.
inline std::string plain(double value) {
    std::string text = sixDecimals(value);
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.') {
        text.pop_back();
    }
    return text;
}

// ⚑ Characters whose strokes never touch. Two closed strokes enclose a light
// patch, and a light patch inside a dark outline is exactly how a reader knows a
// ring, so an ordinary 0 on a close photograph is a fourth one.
class Lettering {
public:
    // Upright, or turned to read along a vertical length.
    Lettering(std::vector<Primitive> &out, double heightMm, bool turned) : out_(out), h_(heightMm), turned_(turned) {}

    static double widthMm(const std::string &text, double heightMm) {
        double width = 0.0;
        for (const char c : text) {
            width += advance(c) * heightMm;
        }
        return width - kSpace * heightMm;
    }

    // Centered on the point given.
    void write(const std::string &text, double centerXMm, double centerYMm) {
        cx_ = centerXMm;
        cy_ = centerYMm;
        x_ = -widthMm(text, h_) / 2.0 / h_;
        for (const char c : text) {
            glyph(c);
            x_ += advance(c);
        }
    }

private:
    // In character heights.
    static constexpr double kStroke = 0.11;
    static constexpr double kGap = 0.09;
    static constexpr double kWidth = 0.65;
    static constexpr double kSpace = 0.25;

    static double advance(char c) {
        switch (c) {
        case 'm': return 1.0 + kSpace;
        case '.':
        case 'I': return kStroke + kSpace;
        case ' ': return 0.4;
        default: return kWidth + kSpace;
        }
    }

    void bar(double x0, double y0, double x1, double y1) {
        Primitive p;
        p.shape = PrimitiveShape::Polygon;
        for (const auto &[x, y] : {std::pair{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}) {
            const double along = (x_ + x) * h_;
            const double down = (y - 0.5) * h_;
            p.verticesMm.emplace_back(turned_ ? cx_ - down : cx_ + along, turned_ ? cy_ + along : cy_ + down);
        }
        out_.push_back(p);
    }

    void glyph(char c) {
        if (c == ' ') {
            return;
        }
        if (c == '.') {
            bar(0.0, 1.0 - kStroke, kStroke, 1.0);
            return;
        }
        if (c == 'I') {
            bar(0.0, 0.0, kStroke, 1.0);
            return;
        }
        if (c == 'm') {
            const double half = (1.0 - kStroke) / 2.0;
            for (int i = 0; i < 3; ++i) {
                bar(i * half, 0.4, i * half + kStroke, 1.0);
            }
            for (int i = 0; i < 2; ++i) {
                bar(i * half + kStroke + kGap, 0.4, (i + 1) * half - kGap, 0.4 + kStroke);
            }
            return;
        }
        // The seven strokes of a digital clock: top, right upper, right lower,
        // bottom, left lower, left upper, middle.
        static const char *const names = "0123456789ABCDEF";
        static const int strokes[16] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07,
                                        0x7F, 0x6F, 0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71};
        const char upper = c == 'd' ? 'D' : c;
        for (int i = 0; i < 16; ++i) {
            if (names[i] != upper) {
                continue;
            }
            const double left = kStroke + kGap;
            const double right = kWidth - kStroke - kGap;
            const double above = 0.5 - kGap / 2.0;
            const double below = 0.5 + kGap / 2.0;
            const int s = strokes[i];
            if (s & 0x01) bar(left, 0.0, right, kStroke);
            if (s & 0x02) bar(kWidth - kStroke, 0.0, kWidth, above);
            if (s & 0x04) bar(kWidth - kStroke, below, kWidth, 1.0);
            if (s & 0x08) bar(left, 1.0 - kStroke, right, 1.0);
            if (s & 0x10) bar(0.0, below, kStroke, 1.0);
            if (s & 0x20) bar(0.0, 0.0, kStroke, above);
            if (s & 0x40) bar(left, 0.5 - kStroke / 2.0, right, 0.5 + kStroke / 2.0);
            return;
        }
        throw std::logic_error(std::string("no lettering for '") + c + "'");
    }

    std::vector<Primitive> &out_;
    double h_;
    bool turned_;
    double x_ = 0.0;
    double cx_ = 0.0;
    double cy_ = 0.0;
};

inline Primitive box(double centerXMm, double centerYMm, double widthMm, double heightMm) {
    Primitive p;
    p.shape = PrimitiveShape::Polygon;
    const double w = widthMm / 2.0;
    const double h = heightMm / 2.0;
    p.verticesMm = {{centerXMm - w, centerYMm - h}, {centerXMm + w, centerYMm - h},
                    {centerXMm + w, centerYMm + h}, {centerXMm - w, centerYMm + h}};
    return p;
}

} // namespace patternfab
