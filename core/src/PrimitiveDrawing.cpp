#include "PrimitiveDrawing.h"

#include <QPainter>
#include <QPainterPath>

namespace patternfab::detail {

void drawPrimitivesMm(QPainter &painter, const std::vector<Primitive> &primitives) {
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);

    for (const auto &primitive : primitives) {
        if (primitive.shape == PrimitiveShape::Polygon) {
            if (primitive.verticesMm.empty()) {
                continue;
            }
            QPainterPath path;
            path.moveTo(primitive.verticesMm[0].first, primitive.verticesMm[0].second);
            for (std::size_t i = 1; i < primitive.verticesMm.size(); ++i) {
                path.lineTo(primitive.verticesMm[i].first, primitive.verticesMm[i].second);
            }
            path.closeSubpath();
            painter.drawPath(path);
        } else if (primitive.holeRadiusMm > 0.0) {
            // One shape with a hole in it, not a white disc on a black one: a
            // cutter follows outlines, and paper is not white ink.
            const QPointF center(primitive.centerXMm, primitive.centerYMm);
            QPainterPath ring;
            ring.setFillRule(Qt::OddEvenFill);
            ring.addEllipse(center, primitive.radiusXMm, primitive.radiusYMm);
            ring.addEllipse(center, primitive.holeRadiusMm, primitive.holeRadiusMm);
            painter.drawPath(ring);
        } else {
            painter.drawEllipse(QPointF(primitive.centerXMm, primitive.centerYMm), primitive.radiusXMm,
                                 primitive.radiusYMm);
        }
    }
}

} // namespace patternfab::detail
