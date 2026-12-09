#include "icons.h"

#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include "style.h"

namespace {

// Рисует иконку в квадрате 24×24 условных единиц.
void drawGlyph(QPainter &p, const QString &n, const QColor &c) {
    QPen pen(c, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    if (n == "plus") {
        p.drawLine(QPointF(12, 5), QPointF(12, 19));
        p.drawLine(QPointF(5, 12), QPointF(19, 12));
    } else if (n == "rect") {
        QPen d = pen;
        d.setDashPattern({2.2, 1.8});
        p.setPen(d);
        p.drawRoundedRect(QRectF(3.5, 5.5, 17, 13), 2, 2);
    } else if (n == "free") {
        QPen d = pen;
        d.setDashPattern({2.2, 1.8});
        p.setPen(d);
        QPainterPath path(QPointF(6, 8));
        path.cubicTo(9, 3, 18, 4, 19.5, 9);
        path.cubicTo(21, 14, 17, 19, 12, 18.5);
        path.cubicTo(7, 18, 3, 13, 6, 8);
        p.drawPath(path);
    } else if (n == "window") {
        p.drawRoundedRect(QRectF(3.5, 4.5, 17, 15), 2, 2);
        p.drawLine(QPointF(3.5, 8.5), QPointF(20.5, 8.5));
        p.drawPoint(QPointF(6, 6.5));
        p.drawPoint(QPointF(8.3, 6.5));
    } else if (n == "full") {
        p.drawPolyline(QPolygonF({{3.5, 8.5}, {3.5, 4.5}, {7.5, 4.5}}));
        p.drawPolyline(QPolygonF({{16.5, 4.5}, {20.5, 4.5}, {20.5, 8.5}}));
        p.drawPolyline(QPolygonF({{20.5, 15.5}, {20.5, 19.5}, {16.5, 19.5}}));
        p.drawPolyline(QPolygonF({{7.5, 19.5}, {3.5, 19.5}, {3.5, 15.5}}));
        p.drawRoundedRect(QRectF(7, 8, 10, 8), 1, 1);
    } else if (n == "clock") {
        p.drawEllipse(QPointF(12, 12), 8, 8);
        p.drawPolyline(QPolygonF({{12, 7.5}, {12, 12}, {15, 14}}));
    } else if (n == "camera") {
        QPainterPath b;
        b.addRoundedRect(QRectF(3, 7, 18, 12), 2.5, 2.5);
        p.drawPath(b);
        p.drawPolyline(QPolygonF({{8.5, 7}, {9.8, 4.8}, {14.2, 4.8}, {15.5, 7}}));
        p.drawEllipse(QPointF(12, 13), 3.3, 3.3);
    } else if (n == "video") {
        p.drawRoundedRect(QRectF(2.5, 6.5, 13, 11), 2.5, 2.5);
        p.drawPolygon(QPolygonF({{15.5, 10.5}, {21, 7.5}, {21, 16.5}, {15.5, 13.5}}));
    } else if (n == "pen") {
        QPainterPath path;
        path.moveTo(15.5, 4.5);
        path.lineTo(19.5, 8.5);
        path.lineTo(9, 19);
        path.lineTo(4.5, 19.5);
        path.lineTo(5, 15);
        path.closeSubpath();
        p.drawPath(path);
        p.drawLine(QPointF(13.5, 6.5), QPointF(17.5, 10.5));
    } else if (n == "marker") {
        QPainterPath path;
        path.moveTo(14, 4);
        path.lineTo(20, 10);
        path.lineTo(12, 18);
        path.lineTo(9.5, 18);
        path.lineTo(6, 14.5);
        path.lineTo(6, 12);
        path.closeSubpath();
        p.drawPath(path);
        p.drawPolyline(QPolygonF({{6, 14.5}, {3.5, 19.5}, {8, 19.5}, {9.5, 18}}));
    } else if (n == "eraser") {
        QPainterPath path;
        path.moveTo(13.5, 4.5);
        path.lineTo(20, 11);
        path.lineTo(12, 19);
        path.lineTo(8, 19);
        path.lineTo(4, 15);
        path.closeSubpath();
        p.drawPath(path);
        p.drawLine(QPointF(8.8, 9.2), QPointF(15.3, 15.7));
        p.drawLine(QPointF(12, 19.5), QPointF(20, 19.5));
    } else if (n == "shapes") {
        p.drawRoundedRect(QRectF(3.5, 3.5, 10, 10), 1.5, 1.5);
        p.drawEllipse(QPointF(15, 15), 5.5, 5.5);
    } else if (n == "redact") {
        p.drawRoundedRect(QRectF(3.5, 5.5, 17, 13), 2, 2);
        p.setBrush(c);
        p.drawRoundedRect(QRectF(6.5, 10, 11, 4), 1, 1);
    } else if (n == "ruler") {
        p.save();
        p.translate(12, 12);
        p.rotate(-45);
        p.drawRoundedRect(QRectF(-10, -4, 20, 8), 1.5, 1.5);
        for (int i = -6; i <= 6; i += 3) p.drawLine(QPointF(i, -4), QPointF(i, i % 2 ? -1.5 : -0.5));
        p.restore();
    } else if (n == "crop") {
        p.drawPolyline(QPolygonF({{7, 3}, {7, 17}, {21, 17}}));
        p.drawPolyline(QPolygonF({{3, 7}, {17, 7}, {17, 21}}));
    } else if (n == "text") {
        p.drawPolyline(QPolygonF({{3.5, 7.5}, {3.5, 3.5}, {7.5, 3.5}}));
        p.drawPolyline(QPolygonF({{16.5, 3.5}, {20.5, 3.5}, {20.5, 7.5}}));
        p.drawPolyline(QPolygonF({{20.5, 16.5}, {20.5, 20.5}, {16.5, 20.5}}));
        p.drawPolyline(QPolygonF({{7.5, 20.5}, {3.5, 20.5}, {3.5, 16.5}}));
        p.drawLine(QPointF(8, 8), QPointF(16, 8));
        p.drawLine(QPointF(12, 8), QPointF(12, 16.5));
    } else if (n == "undo" || n == "redo") {
        p.save();
        if (n == "redo") {
            p.translate(24, 0);
            p.scale(-1, 1);
        }
        QPainterPath path(QPointF(5, 10));
        path.lineTo(14.5, 10);
        path.cubicTo(18, 10, 20, 12.3, 20, 15);
        path.cubicTo(20, 17.7, 18, 20, 14.5, 20);
        path.lineTo(11, 20);
        p.drawPath(path);
        p.drawPolyline(QPolygonF({{9, 6}, {5, 10}, {9, 14}}));
        p.restore();
    } else if (n == "zoomin" || n == "zoomout") {
        p.drawEllipse(QPointF(10.5, 10.5), 6.5, 6.5);
        p.drawLine(QPointF(15.3, 15.3), QPointF(20.5, 20.5));
        p.drawLine(QPointF(7.5, 10.5), QPointF(13.5, 10.5));
        if (n == "zoomin") p.drawLine(QPointF(10.5, 7.5), QPointF(10.5, 13.5));
    } else if (n == "fit") {
        p.drawPolyline(QPolygonF({{4, 9}, {4, 4}, {9, 4}}));
        p.drawLine(QPointF(4, 4), QPointF(9.5, 9.5));
        p.drawPolyline(QPolygonF({{20, 15}, {20, 20}, {15, 20}}));
        p.drawLine(QPointF(20, 20), QPointF(14.5, 14.5));
    } else if (n == "save") {
        QPainterPath path;
        path.moveTo(4.5, 6.5);
        path.quadTo(4.5, 4.5, 6.5, 4.5);
        path.lineTo(16, 4.5);
        path.lineTo(19.5, 8);
        path.lineTo(19.5, 17.5);
        path.quadTo(19.5, 19.5, 17.5, 19.5);
        path.lineTo(6.5, 19.5);
        path.quadTo(4.5, 19.5, 4.5, 17.5);
        path.closeSubpath();
        p.drawPath(path);
        p.drawRect(QRectF(8, 4.5, 7, 4.5));
        p.drawRect(QRectF(7.5, 13, 9, 6.5));
    } else if (n == "copy") {
        p.drawRoundedRect(QRectF(8.5, 8.5, 11, 12), 2, 2);
        p.drawPolyline(QPolygonF({{15.5, 8.5}, {15.5, 5.5}, {14.5, 4.5}, {5.5, 4.5}, {4.5, 5.5}, {4.5, 15.5}, {8.5, 15.5}}));
    } else if (n == "more") {
        p.setBrush(c);
        p.setPen(Qt::NoPen);
        for (double x : {6.0, 12.0, 18.0}) p.drawEllipse(QPointF(x, 12), 1.4, 1.4);
    } else if (n == "close") {
        p.drawLine(QPointF(6, 6), QPointF(18, 18));
        p.drawLine(QPointF(18, 6), QPointF(6, 18));
    } else if (n == "print") {
        p.drawRect(QRectF(7.5, 3.5, 9, 5));
        p.drawRoundedRect(QRectF(3.5, 8.5, 17, 8), 2, 2);
        p.drawRect(QRectF(7.5, 13.5, 9, 7));
    } else if (n == "folder" || n == "open") {
        QPainterPath path;
        path.moveTo(3.5, 6.5);
        path.quadTo(3.5, 4.5, 5.5, 4.5);
        path.lineTo(9.5, 4.5);
        path.lineTo(11.5, 6.5);
        path.lineTo(18.5, 6.5);
        path.quadTo(20.5, 6.5, 20.5, 8.5);
        path.lineTo(20.5, 17.5);
        path.quadTo(20.5, 19.5, 18.5, 19.5);
        path.lineTo(5.5, 19.5);
        path.quadTo(3.5, 19.5, 3.5, 17.5);
        path.closeSubpath();
        p.drawPath(path);
        if (n == "open") {
            p.drawLine(QPointF(12, 16.5), QPointF(12, 10));
            p.drawPolyline(QPolygonF({{9.5, 12.5}, {12, 10}, {14.5, 12.5}}));
        }
    } else if (n == "protractor") {
        QPainterPath arc;
        arc.moveTo(3, 18);
        arc.arcTo(QRectF(3, 6, 18, 24), 180, -180);
        arc.closeSubpath();
        p.drawPath(arc);
        p.drawLine(QPointF(12, 18), QPointF(12, 15.5));
        p.drawLine(QPointF(12, 18), QPointF(16.5, 11.5));
    } else if (n == "textTool") {
        p.drawLine(QPointF(5, 5.5), QPointF(19, 5.5));
        p.drawLine(QPointF(12, 5.5), QPointF(12, 19));
        p.drawLine(QPointF(9.5, 19), QPointF(14.5, 19));
    } else if (n == "pause") {
        p.setBrush(c);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(6.5, 5, 3.6, 14), 1, 1);
        p.drawRoundedRect(QRectF(13.9, 5, 3.6, 14), 1, 1);
    } else if (n == "play") {
        p.setBrush(c);
        p.drawPolygon(QPolygonF({{8, 5}, {19, 12}, {8, 19}}));
    } else if (n == "stop") {
        p.setBrush(c);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(6, 6, 12, 12), 2, 2);
    } else if (n == "record") {
        p.setBrush(QColor(0xe8, 0x11, 0x23));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(12, 12), 6.5, 6.5);
    } else if (n == "trash") {
        p.drawLine(QPointF(4.5, 6.5), QPointF(19.5, 6.5));
        p.drawPolyline(QPolygonF({{9, 6.5}, {9.5, 4}, {14.5, 4}, {15, 6.5}}));
        QPainterPath b;
        b.moveTo(6.5, 6.5);
        b.lineTo(7.5, 19);
        b.quadTo(7.7, 20.5, 9.2, 20.5);
        b.lineTo(14.8, 20.5);
        b.quadTo(16.3, 20.5, 16.5, 19);
        b.lineTo(17.5, 6.5);
        p.drawPath(b);
        p.drawLine(QPointF(10.5, 10), QPointF(10.5, 17));
        p.drawLine(QPointF(13.5, 10), QPointF(13.5, 17));
    } else if (n == "settings") {
        p.drawEllipse(QPointF(12, 12), 3, 3);
        QPainterPath g;
        for (int i = 0; i < 8; ++i) {
            p.save();
            p.translate(12, 12);
            p.rotate(i * 45);
            p.drawLine(QPointF(0, -6.2), QPointF(0, -8.6));
            p.restore();
        }
        p.drawEllipse(QPointF(12, 12), 6.2, 6.2);
    } else if (n == "file") {
        p.drawPolyline(QPolygonF({{14, 3.5}, {6.5, 3.5}, {5.5, 4.5}, {5.5, 19.5}, {6.5, 20.5}, {17.5, 20.5}, {18.5, 19.5}, {18.5, 8}, {14, 3.5}}));
        p.drawPolyline(QPolygonF({{14, 3.5}, {14, 8}, {18.5, 8}}));
    } else if (n == "mic") {
        p.drawRoundedRect(QRectF(9, 3.5, 6, 11), 3, 3);
        QPainterPath a;
        a.moveTo(6, 11);
        a.cubicTo(6, 19, 18, 19, 18, 11);
        p.drawPath(a);
        p.drawLine(QPointF(12, 17), QPointF(12, 20.5));
    } else if (n == "speaker") {
        p.drawPolygon(QPolygonF({{4, 9.5}, {7.5, 9.5}, {12, 5.5}, {12, 18.5}, {7.5, 14.5}, {4, 14.5}}));
        QPainterPath w;
        w.moveTo(15, 9);
        w.quadTo(17, 12, 15, 15);
        w.moveTo(17.5, 6.5);
        w.quadTo(21.5, 12, 17.5, 17.5);
        p.drawPath(w);
    } else if (n == "chevron") {
        p.drawPolyline(QPolygonF({{7, 10}, {12, 15}, {17, 10}}));
    }
}

class GlyphEngine : public QIconEngine {
public:
    GlyphEngine(const QString &name, const QColor &color, const QColor &stripe)
        : m_name(name), m_color(color), m_stripe(stripe) {}

    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State) override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->translate(rect.topLeft());
        p->scale(rect.width() / 24.0, rect.height() / 24.0);
        QColor c = m_color.isValid() ? m_color : Style::fg();
        if (m_color == QColor(1, 2, 3)) c = Style::accentFg();
        if (mode == QIcon::Disabled) c = Style::isDark() ? QColor(0x6e, 0x6e, 0x6e) : QColor(0xa0, 0xa0, 0xa0);
        if (m_stripe.isValid()) {
            // Инструмент чуть меньше, снизу полоска выбранного цвета.
            p->save();
            p->translate(2.4, 0);
            p->scale(0.8, 0.8);
            drawGlyph(*p, m_name, c);
            p->restore();
            QColor s = m_stripe;
            if (mode == QIcon::Disabled) s = c;
            p->setPen(QPen(QColor(0, 0, 0, 60), 0.6));
            p->setBrush(s);
            p->drawRoundedRect(QRectF(4, 20, 16, 3.2), 1.4, 1.4);
        } else {
            drawGlyph(*p, m_name, c);
        }
        p->restore();
    }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override {
        QPixmap pm(size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(0, 0), size), mode, state);
        return pm;
    }

    QIconEngine *clone() const override { return new GlyphEngine(m_name, m_color, m_stripe); }

private:
    QString m_name;
    QColor m_color;
    QColor m_stripe;
};

}  // namespace

namespace Icons {

QIcon get(const QString &name, const QColor &color) {
    return QIcon(new GlyphEngine(name, color, QColor()));
}

QIcon onAccent(const QString &name) {
    return QIcon(new GlyphEngine(name, QColor(1, 2, 3), QColor()));
}

QIcon tool(const QString &name, const QColor &stripe) {
    return QIcon(new GlyphEngine(name, QColor(), stripe));
}

}  // namespace Icons
