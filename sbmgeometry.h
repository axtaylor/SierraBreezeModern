// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QFont>
#include <QPainterPath>

namespace SierraBreezeModern
{
    struct CornerRadii
    {
        qreal topLeft = 0;
        qreal topRight = 0;
        qreal bottomRight = 0;
        qreal bottomLeft = 0;

        QPainterPath path(const QRectF &rect) const
        {
            QPainterPath path;
            if (rect.isEmpty())
                return path;

            if (!topLeft && !topRight && !bottomRight && !bottomLeft)
            {
                path.addRect(rect);
                return path;
            }

            const qreal limit = qMin(rect.width(), rect.height()) / 2;
            const qreal tl = qMin(topLeft, limit);
            const qreal tr = qMin(topRight, limit);
            const qreal br = qMin(bottomRight, limit);
            const qreal bl = qMin(bottomLeft, limit);
            path.moveTo(rect.left(), rect.top() + tl);
            path.quadTo(rect.topLeft(), rect.topLeft() + QPointF(tl, 0));
            path.lineTo(rect.right() - tr, rect.top());
            path.quadTo(rect.topRight(), rect.topRight() + QPointF(0, tr));
            path.lineTo(rect.right(), rect.bottom() - br);
            path.quadTo(rect.bottomRight(), rect.bottomRight() - QPointF(br, 0));
            path.lineTo(rect.left() + bl, rect.bottom());
            path.quadTo(rect.bottomLeft(), rect.bottomLeft() - QPointF(0, bl));
            path.closeSubpath();
            return path;
        }
    };

    inline CornerRadii windowCorners(qreal radius, Qt::Edges edges, bool maximized,
                                     bool roundMaximized, bool roundBottom)
    {
        if (maximized)
            return roundMaximized ? CornerRadii{radius, radius, 0, 0} : CornerRadii{};

        const qreal top = edges.testFlag(Qt::TopEdge) ? 0 : radius;
        const qreal bottom = roundBottom && !edges.testFlag(Qt::BottomEdge) ? radius : 0;
        return {edges.testFlag(Qt::LeftEdge) ? 0 : top,
                edges.testFlag(Qt::RightEdge) ? 0 : top,
                edges.testFlag(Qt::RightEdge) ? 0 : bottom,
                edges.testFlag(Qt::LeftEdge) ? 0 : bottom};
    }

    inline QRectF titleBarRect(const QRectF &frame, qreal height)
    {
        return QRectF(frame.topLeft(), QSizeF(frame.width(), height));
    }

    inline QFont titleFont(QFont font, bool fractionalSpacing)
    {
        // Keep vertical hinting and let Qt shape the text with fractional horizontal advances.
        if (fractionalSpacing)
            font.setHintingPreference(QFont::PreferVerticalHinting);
        return font;
    }

    inline QRectF captionBounds(QRectF area, const QRectF &leftButtons, const QRectF &rightButtons,
                                qreal gap, qreal offset)
    {
        const qreal left = leftButtons.isEmpty() ? area.left() + offset : qMax(area.left(), leftButtons.right());
        const qreal right = rightButtons.isEmpty() ? area.right() - offset : qMin(area.right(), rightButtons.left());
        area.setLeft(left + gap);
        area.setRight(right - gap);
        return area.isEmpty() ? QRectF() : area;
    }
}
