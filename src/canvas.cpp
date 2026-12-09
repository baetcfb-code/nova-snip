#include "canvas.h"

#include <QKeyEvent>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPathStroker>
#include <QRegularExpression>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>

namespace {
const int kUndoLimit = 50;

double dist(const QPointF &a, const QPointF &b) {
    return std::hypot(a.x() - b.x(), a.y() - b.y());
}
}  // namespace

Canvas::Canvas(QWidget *parent) : QWidget(parent) {
    setMouseTracking(true);
    m_colors[int(Tool::Pen)] = QColor(0xE8, 0x11, 0x23);
    m_colors[int(Tool::Marker)] = QColor(0xFF, 0xE6, 0x00);
    m_colors[int(Tool::Rect)] = QColor(0xE8, 0x11, 0x23);
    m_colors[int(Tool::Ellipse)] = QColor(0xE8, 0x11, 0x23);
    m_colors[int(Tool::Line)] = QColor(0xE8, 0x11, 0x23);
    m_colors[int(Tool::Arrow)] = QColor(0xE8, 0x11, 0x23);
    m_widths[int(Tool::Pen)] = 5;
    m_widths[int(Tool::Marker)] = 24;
    m_widths[int(Tool::Rect)] = 5;
    m_widths[int(Tool::Ellipse)] = 5;
    m_widths[int(Tool::Line)] = 5;
    m_widths[int(Tool::Arrow)] = 5;
    m_colors[int(Tool::Text)] = QColor(0xE8, 0x11, 0x23);
    m_widths[int(Tool::Text)] = 32;
    setTool(Tool::Pen);
}

void Canvas::setImage(const QImage &img) {
    m_base = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    m_base.setDevicePixelRatio(1.0);
    m_items.clear();
    m_undo.clear();
    m_redo.clear();
    m_words.clear();
    m_modified = false;
    m_rulerCenter = QPointF(m_base.width() / 2.0, m_base.height() / 2.0);
    m_rulerAngle = 0;
    m_protCenter = m_rulerCenter;
    m_protRadius = std::min(m_base.width(), m_base.height()) * 0.3;
    if (m_textEdit) {
        m_textEdit->deleteLater();
        m_textEdit = nullptr;
    }
    if (m_tool == Tool::Crop) m_crop = QRectF(m_base.rect());
    updateSize();
    emit changed();
}

double Canvas::scale() const {
    return m_zoom / devicePixelRatioF();
}

QPointF Canvas::toImage(const QPointF &w) const {
    return w / scale();
}

void Canvas::updateSize() {
    if (m_base.isNull()) {
        setFixedSize(1, 1);
        return;
    }
    setFixedSize(qCeil(m_base.width() * scale()), qCeil(m_base.height() * scale()));
    update();
}

QSize Canvas::sizeHint() const {
    return size();
}

void Canvas::setZoom(double z) {
    z = std::clamp(z, 0.1, 8.0);
    if (qFuzzyCompare(z, m_zoom)) return;
    m_zoom = z;
    updateSize();
    emit zoomChanged(m_zoom);
}

void Canvas::fitTo(const QSize &vp) {
    if (m_base.isNull()) return;
    const double dpr = devicePixelRatioF();
    const double s = std::min(double(vp.width()) / m_base.width(), double(vp.height()) / m_base.height());
    setZoom(std::min(1.0, s * dpr));
}

void Canvas::setTool(Tool t) {
    commitText();
    if (m_tool == Tool::Crop && t != Tool::Crop) m_crop = QRectF();
    m_tool = t;
    if (t == Tool::Crop) m_crop = QRectF(m_base.rect());
    switch (t) {
    case Tool::Crop: setCursor(Qt::ArrowCursor); break;
    case Tool::TextSelect:
    case Tool::Text: setCursor(Qt::IBeamCursor); break;
    case Tool::Eraser: setCursor(Qt::PointingHandCursor); break;
    default: setCursor(Qt::CrossCursor); break;
    }
    update();
}

void Canvas::pushUndo() {
    m_undo.push_back({m_base, m_items});
    if (m_undo.size() > kUndoLimit) m_undo.removeFirst();
    m_redo.clear();
    m_modified = true;
}

void Canvas::undo() {
    if (m_undo.isEmpty()) return;
    m_redo.push_back({m_base, m_items});
    State s = m_undo.takeLast();
    const bool sizeChanged = s.base.size() != m_base.size();
    m_base = s.base;
    m_items = s.items;
    if (sizeChanged) m_words.clear();
    m_modified = true;
    updateSize();
    emit changed();
}

void Canvas::redo() {
    if (m_redo.isEmpty()) return;
    m_undo.push_back({m_base, m_items});
    State s = m_redo.takeLast();
    const bool sizeChanged = s.base.size() != m_base.size();
    m_base = s.base;
    m_items = s.items;
    if (sizeChanged) m_words.clear();
    m_modified = true;
    updateSize();
    emit changed();
}

// ---------- Рисование элементов ----------

void Canvas::drawItem(QPainter &p, const Item &it) const {
    p.save();
    QColor c = it.color;
    switch (it.type) {
    case Tool::Pen:
    case Tool::Marker: {
        if (it.type == Tool::Marker) {
            c.setAlpha(110);
            p.setCompositionMode(QPainter::CompositionMode_Multiply);
        }
        QPen pen(c, it.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        if (it.pts.size() == 1) {
            p.drawPoint(it.pts.first());
        } else {
            QPainterPath path(it.pts.first());
            for (int i = 1; i < it.pts.size(); ++i) path.lineTo(it.pts[i]);
            p.drawPath(path);
        }
        break;
    }
    case Tool::Rect:
    case Tool::Ellipse: {
        if (it.pts.size() < 2) break;
        p.setPen(QPen(c, it.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        const QRectF r = QRectF(it.pts[0], it.pts[1]).normalized();
        if (it.type == Tool::Rect)
            p.drawRect(r);
        else
            p.drawEllipse(r);
        break;
    }
    case Tool::Line:
    case Tool::Arrow: {
        if (it.pts.size() < 2) break;
        p.setPen(QPen(c, it.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(it.pts[0], it.pts[1]);
        if (it.type == Tool::Arrow) {
            const QPointF a = it.pts[0], b = it.pts[1];
            const double ang = std::atan2(b.y() - a.y(), b.x() - a.x());
            const double len = std::max(14.0, it.width * 4.0);
            const double spread = qDegreesToRadians(28.0);
            QPolygonF head;
            head << b << b - QPointF(len * std::cos(ang - spread), len * std::sin(ang - spread))
                 << b - QPointF(len * std::cos(ang + spread), len * std::sin(ang + spread));
            p.setBrush(c);
            p.drawPolygon(head);
        }
        break;
    }
    case Tool::Text: {
        if (it.pts.isEmpty()) break;
        QFont f("Ubuntu");
        f.setPixelSize(qMax(4, int(it.width)));
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(c);
        p.drawText(textRect(it), Qt::AlignLeft | Qt::AlignTop | Qt::TextDontClip, it.text);
        break;
    }
    case Tool::Redact: {
        if (it.pts.size() < 2) break;
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::black);
        p.drawRect(QRectF(it.pts[0], it.pts[1]).normalized());
        break;
    }
    default: break;
    }
    p.restore();
}

QImage Canvas::render() const {
    QImage out = m_base.copy();
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    for (const Item &it : m_items) drawItem(p, it);
    return out;
}

void Canvas::paintEvent(QPaintEvent *) {
    QPainter p(this);
    if (m_base.isNull()) return;
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform, m_zoom < 1.0);
    p.scale(scale(), scale());

    // Клетка под прозрачными участками (снимок произвольной формы).
    if (m_base.hasAlphaChannel()) {
        const int cell = 12;
        for (int y = 0; y < m_base.height(); y += cell)
            for (int x = 0; x < m_base.width(); x += cell)
                p.fillRect(x, y, cell, cell, ((x / cell + y / cell) % 2) ? QColor(230, 230, 230) : Qt::white);
    }
    p.drawImage(0, 0, m_base);
    for (const Item &it : m_items) drawItem(p, it);
    if (m_drawing) drawItem(p, m_current);

    // Найденный текст
    if (!m_words.isEmpty()) {
        p.setPen(Qt::NoPen);
        for (const OcrWord &w : m_words)
            p.fillRect(w.box.adjusted(-2, -2, 2, 2),
                       w.selected ? QColor(0, 103, 192, 110) : QColor(0, 103, 192, 40));
        if (m_selecting) {
            p.setPen(QPen(QColor(0, 103, 192), 1.5 / scale(), Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRectF(m_selStart, m_selEnd).normalized());
        }
    }
    if (m_rulerOn) drawRuler(p);
    if (m_protOn) drawProtractor(p);
    if (m_tool == Tool::Crop) drawCrop(p);
}

// ---------- Линейка ----------

QRectF Canvas::rulerLocalRect() const {
    const double len = 1.5 * std::hypot(double(m_base.width()), double(m_base.height()));
    const double thick = 64.0 / scale();
    return QRectF(-len / 2, -thick / 2, len, thick);
}

QTransform Canvas::rulerTransform() const {
    QTransform t;
    t.translate(m_rulerCenter.x(), m_rulerCenter.y());
    t.rotate(m_rulerAngle);
    return t;
}

bool Canvas::onRuler(const QPointF &pt) const {
    if (!m_rulerOn) return false;
    return rulerLocalRect().contains(rulerTransform().inverted().map(pt));
}

QPointF Canvas::snapToRuler(const QPointF &pt) const {
    if (m_snapCircle) {
        const QPointF v = pt - m_protCenter;
        const double len = std::hypot(v.x(), v.y());
        if (len < 1e-6) return pt;
        return m_protCenter + v / len * (m_protRadius + toolWidth(m_tool) / 2);
    }
    if (!m_snapEdge) return pt;
    QPointF local = rulerTransform().inverted().map(pt);
    const double half = rulerLocalRect().height() / 2;
    local.setY(m_snapEdge * (half + toolWidth(m_tool) / 2));
    return rulerTransform().map(local);
}

void Canvas::drawRuler(QPainter &p) const {
    p.save();
    p.setTransform(rulerTransform(), true);
    const QRectF r = rulerLocalRect();
    const double s = scale();
    p.setPen(QPen(QColor(120, 120, 120), 1.0 / s));
    p.setBrush(QColor(250, 250, 250, 215));
    p.drawRect(r);
    // Деления каждые 10 единиц экрана, длинные — каждые 50.
    const double step = 10.0 / s;
    int i = 0;
    for (double x = 0; x <= r.right(); x += step, ++i) {
        const double h = (i % 5 == 0 ? 14.0 : 7.0) / s;
        p.drawLine(QPointF(x, r.top()), QPointF(x, r.top() + h));
        p.drawLine(QPointF(x, r.bottom()), QPointF(x, r.bottom() - h));
        if (x > 0) {
            p.drawLine(QPointF(-x, r.top()), QPointF(-x, r.top() + h));
            p.drawLine(QPointF(-x, r.bottom()), QPointF(-x, r.bottom() - h));
        }
    }
    QFont f;
    f.setPixelSize(qMax(1, int(13.0 / s)));
    p.setFont(f);
    p.setPen(QColor(40, 40, 40));
    double shown = std::fmod(-m_rulerAngle, 360.0);
    if (shown < 0) shown += 360.0;
    p.drawText(QRectF(-60 / s, r.top(), 120 / s, r.height()), Qt::AlignCenter,
               QString("%1°").arg(qRound(shown) % 360));
    p.restore();
}

// ---------- Обрезка ----------

int Canvas::cropHandleAt(const QPointF &pt) const {
    if (m_crop.isNull()) return -1;
    const double tol = 12.0 / scale();
    const QRectF r = m_crop;
    const QPointF pts[8] = {r.topLeft(), {r.center().x(), r.top()}, r.topRight(), {r.right(), r.center().y()},
                            r.bottomRight(), {r.center().x(), r.bottom()}, r.bottomLeft(), {r.left(), r.center().y()}};
    for (int i = 0; i < 8; ++i)
        if (std::abs(pt.x() - pts[i].x()) <= tol && std::abs(pt.y() - pts[i].y()) <= tol) return i;
    if (r.contains(pt)) return 8;
    return -1;
}

void Canvas::drawCrop(QPainter &p) const {
    if (m_crop.isNull()) return;
    QPainterPath all;
    all.addRect(QRectF(m_base.rect()));
    QPainterPath hole;
    hole.addRect(m_crop);
    p.fillPath(all.subtracted(hole), QColor(0, 0, 0, 130));
    const double s = scale();
    p.setPen(QPen(Qt::white, 2.0 / s));
    p.setBrush(Qt::NoBrush);
    p.drawRect(m_crop);
    // Сетка третей
    p.setPen(QPen(QColor(255, 255, 255, 120), 1.0 / s));
    for (int k = 1; k < 3; ++k) {
        const double x = m_crop.left() + m_crop.width() * k / 3;
        const double y = m_crop.top() + m_crop.height() * k / 3;
        p.drawLine(QPointF(x, m_crop.top()), QPointF(x, m_crop.bottom()));
        p.drawLine(QPointF(m_crop.left(), y), QPointF(m_crop.right(), y));
    }
    // Уголки-ручки
    const double L = 22.0 / s, W = 5.0 / s;
    p.setPen(QPen(Qt::white, W, Qt::SolidLine, Qt::SquareCap));
    const QRectF r = m_crop;
    p.drawLine(r.topLeft(), r.topLeft() + QPointF(L, 0));
    p.drawLine(r.topLeft(), r.topLeft() + QPointF(0, L));
    p.drawLine(r.topRight(), r.topRight() - QPointF(L, 0));
    p.drawLine(r.topRight(), r.topRight() + QPointF(0, L));
    p.drawLine(r.bottomLeft(), r.bottomLeft() + QPointF(L, 0));
    p.drawLine(r.bottomLeft(), r.bottomLeft() - QPointF(0, L));
    p.drawLine(r.bottomRight(), r.bottomRight() - QPointF(L, 0));
    p.drawLine(r.bottomRight(), r.bottomRight() - QPointF(0, L));
}

void Canvas::applyCrop() {
    if (m_crop.isNull()) return;
    const QRect r = m_crop.toAlignedRect().intersected(m_base.rect());
    if (r.width() < 2 || r.height() < 2 || r == m_base.rect()) return;
    pushUndo();
    m_base = render().copy(r);
    m_items.clear();
    m_words.clear();
    m_crop = QRectF(m_base.rect());
    m_rulerCenter = QPointF(m_base.width() / 2.0, m_base.height() / 2.0);
    updateSize();
    emit changed();
}

void Canvas::cancelCrop() {
    m_crop = QRectF(m_base.rect());
    update();
}

// ---------- Ластик ----------

QPainterPath Canvas::itemShape(const Item &it) const {
    QPainterPath path;
    if (it.pts.isEmpty()) return path;
    switch (it.type) {
    case Tool::Pen:
    case Tool::Marker:
    case Tool::Line:
    case Tool::Arrow:
        path.moveTo(it.pts.first());
        for (int i = 1; i < it.pts.size(); ++i) path.lineTo(it.pts[i]);
        if (it.pts.size() == 1) path.lineTo(it.pts.first() + QPointF(0.1, 0.1));
        break;
    case Tool::Rect:
        if (it.pts.size() >= 2) path.addRect(QRectF(it.pts[0], it.pts[1]).normalized());
        break;
    case Tool::Ellipse:
        if (it.pts.size() >= 2) path.addEllipse(QRectF(it.pts[0], it.pts[1]).normalized());
        break;
    case Tool::Redact:
        if (it.pts.size() >= 2) path.addRect(QRectF(it.pts[0], it.pts[1]).normalized());
        return path;
    case Tool::Text:
        path.addRect(textRect(it).adjusted(-4, -4, 4, 4));
        return path;  // закрашенный прямоугольник: попадание по всей площади
    default: break;
    }
    QPainterPathStroker st;
    st.setWidth(it.width + 2 * (10.0 / scale()));
    st.setCapStyle(Qt::RoundCap);
    st.setJoinStyle(Qt::RoundJoin);
    return st.createStroke(path);
}

void Canvas::eraseAt(const QPointF &pt) {
    for (int i = m_items.size() - 1; i >= 0; --i) {
        if (itemShape(m_items[i]).contains(pt)) {
            if (!m_erasedThisDrag) {
                pushUndo();
                m_erasedThisDrag = true;
            }
            m_items.remove(i);
            update();
            emit changed();
        }
    }
}

// ---------- Мышь ----------

void Canvas::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton || m_base.isNull()) return;
    const QPointF pt = toImage(e->position());

    if (m_tool == Tool::Crop) {
        m_cropHandle = cropHandleAt(pt);
        m_cropGrab = pt;
        m_cropStart = m_crop;
        return;
    }
    if (m_rulerOn && onRuler(pt)) {
        m_movingRuler = true;
        m_rulerGrab = pt - m_rulerCenter;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (m_protOn && onProtractor(pt)) {
        m_movingProt = true;
        m_rulerGrab = pt - m_protCenter;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (m_tool == Tool::Text) {
        if (m_textEdit) {
            commitText();
            return;
        }
        startText(pt);
        return;
    }
    switch (m_tool) {
    case Tool::Eraser:
        m_erasedThisDrag = false;
        m_drawing = true;
        eraseAt(pt);
        return;
    case Tool::TextSelect:
        m_selecting = true;
        m_selStart = m_selEnd = pt;
        update();
        return;
    case Tool::None:
    case Tool::Crop:
        return;
    default: break;
    }

    // Начинаем рисовать. Если начали у края линейки — линия пойдёт ровно вдоль неё.
    m_snapEdge = 0;
    m_snapCircle = false;
    if (m_protOn && m_tool != Tool::Rect && m_tool != Tool::Ellipse && m_tool != Tool::Redact) {
        const double d = dist(pt, m_protCenter);
        if (std::abs(d - m_protRadius) < 28.0 / scale()) m_snapCircle = true;
    }
    if (m_rulerOn && m_tool != Tool::Rect && m_tool != Tool::Ellipse && m_tool != Tool::Redact) {
        const QPointF local = rulerTransform().inverted().map(pt);
        const QRectF r = rulerLocalRect();
        const double tol = 28.0 / scale();
        if (std::abs(local.y() - r.top()) < tol) m_snapEdge = -1;
        else if (std::abs(local.y() - r.bottom()) < tol) m_snapEdge = 1;
    }
    m_drawing = true;
    m_current = Item();
    m_current.type = m_tool;
    m_current.color = toolColor(m_tool);
    m_current.width = m_tool == Tool::Redact ? 0 : toolWidth(m_tool);
    const QPointF p0 = snapToRuler(pt);
    m_current.pts = {p0};
    if (m_tool != Tool::Pen && m_tool != Tool::Marker) m_current.pts.push_back(p0);
    update();
}

void Canvas::mouseMoveEvent(QMouseEvent *e) {
    const QPointF pt = toImage(e->position());

    if (m_tool == Tool::Crop) {
        if (!(e->buttons() & Qt::LeftButton) || m_cropHandle < 0) {
            static const Qt::CursorShape shapes[9] = {Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor,
                                                      Qt::SizeHorCursor,   Qt::SizeFDiagCursor, Qt::SizeVerCursor,
                                                      Qt::SizeBDiagCursor, Qt::SizeHorCursor,   Qt::SizeAllCursor};
            const int h = cropHandleAt(pt);
            setCursor(h >= 0 ? shapes[h] : Qt::ArrowCursor);
            return;
        }
        const QPointF d = pt - m_cropGrab;
        QRectF r = m_cropStart;
        const QRectF img(m_base.rect());
        switch (m_cropHandle) {
        case 0: r.setTopLeft(r.topLeft() + d); break;
        case 1: r.setTop(r.top() + d.y()); break;
        case 2: r.setTopRight(r.topRight() + d); break;
        case 3: r.setRight(r.right() + d.x()); break;
        case 4: r.setBottomRight(r.bottomRight() + d); break;
        case 5: r.setBottom(r.bottom() + d.y()); break;
        case 6: r.setBottomLeft(r.bottomLeft() + d); break;
        case 7: r.setLeft(r.left() + d.x()); break;
        case 8: {
            r.translate(d);
            if (r.left() < 0) r.moveLeft(0);
            if (r.top() < 0) r.moveTop(0);
            if (r.right() > img.right()) r.moveRight(img.right());
            if (r.bottom() > img.bottom()) r.moveBottom(img.bottom());
            break;
        }
        }
        r = r.normalized().intersected(img);
        if (r.width() >= 8 && r.height() >= 8) m_crop = r;
        update();
        return;
    }
    if (m_movingRuler) {
        m_rulerCenter = pt - m_rulerGrab;
        update();
        return;
    }
    if (m_movingProt) {
        m_protCenter = pt - m_rulerGrab;
        update();
        return;
    }
    if (m_selecting) {
        m_selEnd = pt;
        const QRectF sel = QRectF(m_selStart, m_selEnd).normalized();
        for (OcrWord &w : m_words) w.selected = sel.intersects(QRectF(w.box));
        update();
        return;
    }
    if (!m_drawing) {
        if (m_rulerOn || m_protOn) {
            const bool text = m_tool == Tool::TextSelect || m_tool == Tool::Text;
            setCursor(onGuide(pt) ? Qt::OpenHandCursor : (text ? Qt::IBeamCursor : Qt::CrossCursor));
        }
        return;
    }
    if (m_tool == Tool::Eraser) {
        eraseAt(pt);
        return;
    }
    const QPointF sp = snapToRuler(pt);
    if (m_tool == Tool::Pen || m_tool == Tool::Marker) {
        if (dist(sp, m_current.pts.last()) >= 0.8) m_current.pts.push_back(sp);
    } else {
        m_current.pts[1] = sp;
    }
    update();
}

void Canvas::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton) return;
    if (m_tool == Tool::Crop) {
        m_cropHandle = -1;
        return;
    }
    if (m_movingRuler || m_movingProt) {
        m_movingRuler = m_movingProt = false;
        setCursor(Qt::OpenHandCursor);
        return;
    }
    if (m_selecting) {
        m_selecting = false;
        const QPointF pt = toImage(e->position());
        if (dist(pt, m_selStart) < 3 / scale()) {
            // Щелчок: выделить одно слово или снять выделение.
            for (OcrWord &w : m_words) w.selected = QRectF(w.box).adjusted(-3, -3, 3, 3).contains(pt);
        }
        update();
        emit selectionChanged();
        return;
    }
    if (!m_drawing) return;
    m_drawing = false;
    if (m_tool == Tool::Eraser) return;

    bool keep = true;
    if (m_current.pts.size() >= 2 && m_tool != Tool::Pen && m_tool != Tool::Marker)
        keep = dist(m_current.pts[0], m_current.pts[1]) > 2;
    if (keep) {
        pushUndo();
        m_items.push_back(m_current);
        emit changed();
    }
    m_snapEdge = 0;
    m_snapCircle = false;
    update();
}

void Canvas::wheelEvent(QWheelEvent *e) {
    const QPointF pt = toImage(e->position());
    if (m_rulerOn && onRuler(pt)) {
        int delta = e->angleDelta().y();
        if (delta == 0) delta = e->angleDelta().x();
        const double step = (e->modifiers() & Qt::ShiftModifier) ? 15.0 : 1.0;
        m_rulerAngle += delta > 0 ? -step : step;
        m_rulerAngle = std::fmod(m_rulerAngle, 360.0);
        update();
        e->accept();
        return;
    }
    if (m_protOn && onProtractor(pt)) {
        const int delta = e->angleDelta().y() ? e->angleDelta().y() : e->angleDelta().x();
        m_protRadius = std::clamp(m_protRadius * (delta > 0 ? 1.06 : 1 / 1.06), 40.0 / scale(),
                                  double(std::max(m_base.width(), m_base.height())));
        update();
        e->accept();
        return;
    }
    if (e->modifiers() & Qt::ControlModifier) {
        setZoom(m_zoom * (e->angleDelta().y() > 0 ? 1.1 : 1 / 1.1));
        e->accept();
        return;
    }
    e->ignore();
}

void Canvas::setRuler(bool on) {
    m_rulerOn = on;
    if (on && !m_base.isNull()) {
        // Ставим линейку по центру видимой части.
        m_rulerCenter = QPointF(m_base.width() / 2.0, m_base.height() / 2.0);
        if (parentWidget()) {
            const QRect vis = visibleRegion().boundingRect();
            if (!vis.isEmpty()) m_rulerCenter = toImage(QPointF(vis.center()));
        }
    }
    update();
}

// ---------- Распознанный текст ----------

void Canvas::setOcrWords(const QVector<OcrWord> &words) {
    m_words = words;
    update();
}

void Canvas::clearOcr() {
    m_words.clear();
    m_selecting = false;
    update();
}

bool Canvas::hasSelectedWords() const {
    return std::any_of(m_words.begin(), m_words.end(), [](const OcrWord &w) { return w.selected; });
}

QString Canvas::ocrText(bool onlySelected) const {
    QString out;
    int lastBlock = -1, lastPar = -1, lastLine = -1;
    for (const OcrWord &w : m_words) {
        if (onlySelected && !w.selected) continue;
        if (lastBlock != -1) {
            if (w.block != lastBlock || w.par != lastPar)
                out += "\n\n";
            else if (w.line != lastLine)
                out += "\n";
            else
                out += " ";
        }
        out += w.text;
        lastBlock = w.block;
        lastPar = w.par;
        lastLine = w.line;
    }
    return out;
}

int Canvas::quickRedact() {
    // Закрашиваем адреса почты и номера телефонов.
    static const QRegularExpression email(R"([\w.+-]+@[\w-]+\.[\w.-]+)");
    static const QRegularExpression phoneChars(R"(^[+\d()\-–.]+$)");
    QVector<QRect> boxes;

    for (const OcrWord &w : m_words)
        if (email.match(w.text).hasMatch()) boxes.push_back(w.box);

    // Телефон может быть разбит на несколько слов: «+000 000 00 00 00».
    for (int i = 0; i < m_words.size();) {
        int j = i;
        QString digits;
        QRect box;
        while (j < m_words.size() && m_words[j].line == m_words[i].line && m_words[j].par == m_words[i].par &&
               m_words[j].block == m_words[i].block && phoneChars.match(m_words[j].text).hasMatch()) {
            for (QChar ch : m_words[j].text)
                if (ch.isDigit()) digits += ch;
            box = box.isNull() ? m_words[j].box : box.united(m_words[j].box);
            ++j;
        }
        if (j > i) {
            if (digits.size() >= 7 && digits.size() <= 15) boxes.push_back(box);
            i = j;
        } else {
            ++i;
        }
    }
    if (boxes.isEmpty()) return 0;
    pushUndo();
    for (const QRect &b : boxes) {
        Item it;
        it.type = Tool::Redact;
        it.color = Qt::black;
        const QRect r = b.adjusted(-3, -3, 3, 3);
        it.pts = {QPointF(r.topLeft()), QPointF(r.bottomRight()) + QPointF(1, 1)};
        m_items.push_back(it);
    }
    update();
    emit changed();
    return boxes.size();
}

// ---------- Транспортир ----------

void Canvas::setProtractor(bool on) {
    m_protOn = on;
    if (on && !m_base.isNull()) {
        m_protCenter = QPointF(m_base.width() / 2.0, m_base.height() / 2.0);
        const QRect vis = visibleRegion().boundingRect();
        if (!vis.isEmpty()) {
            m_protCenter = toImage(QPointF(vis.center()));
            m_protRadius = std::min(vis.width(), vis.height()) * 0.3 / scale();
        }
    }
    update();
}

bool Canvas::onProtractor(const QPointF &pt) const {
    return m_protOn && dist(pt, m_protCenter) <= m_protRadius;
}

void Canvas::drawProtractor(QPainter &p) const {
    const double s = scale();
    const double R = m_protRadius;
    p.save();
    p.translate(m_protCenter);
    p.setPen(QPen(QColor(120, 120, 120), 1.0 / s));
    p.setBrush(QColor(250, 250, 250, 170));
    p.drawEllipse(QPointF(0, 0), R, R);
    // Деления: каждый градус, длиннее — каждые 5° и 10°, подписи — каждые 30°.
    QFont f;
    f.setPixelSize(qMax(1, int(11.0 / s)));
    p.setFont(f);
    for (int deg = 0; deg < 360; ++deg) {
        const double a = qDegreesToRadians(double(deg));
        const double len = (deg % 10 == 0 ? 14.0 : deg % 5 == 0 ? 9.0 : 5.0) / s;
        const QPointF dir(std::cos(a), -std::sin(a));
        p.drawLine(dir * R, dir * (R - len));
        if (deg % 30 == 0) {
            const QPointF tp = dir * (R - 28.0 / s);
            p.setPen(QColor(40, 40, 40));
            p.drawText(QRectF(tp.x() - 20 / s, tp.y() - 8 / s, 40 / s, 16 / s), Qt::AlignCenter,
                       QString("%1°").arg(deg));
            p.setPen(QPen(QColor(120, 120, 120), 1.0 / s));
        }
    }
    // Центр и горизонтальная ось
    p.drawLine(QPointF(-R + 30 / s, 0), QPointF(R - 30 / s, 0));
    p.drawLine(QPointF(0, -8 / s), QPointF(0, 8 / s));
    p.restore();
}

void Canvas::clearAll() {
    commitText();
    if (m_items.isEmpty()) return;
    pushUndo();
    m_items.clear();
    update();
    emit changed();
}

// ---------- Текст ----------

QRectF Canvas::textRect(const Item &it) const {
    QFont f("Ubuntu");
    f.setPixelSize(qMax(4, int(it.width)));
    f.setWeight(QFont::DemiBold);
    const QFontMetricsF fm(f);
    const QRectF r = fm.boundingRect(QRectF(0, 0, 100000, 100000), Qt::AlignLeft | Qt::AlignTop, it.text);
    return QRectF(it.pts.isEmpty() ? QPointF() : it.pts.first(), r.size());
}

void Canvas::startText(const QPointF &pt) {
    m_textPos = pt;
    m_textEdit = new QLineEdit(this);
    m_textEdit->setFrame(false);
    QFont f("Ubuntu");
    f.setPixelSize(qMax(8, int(toolWidth(Tool::Text) * scale())));
    f.setWeight(QFont::DemiBold);
    m_textEdit->setFont(f);
    const QColor c = toolColor(Tool::Text);
    m_textEdit->setStyleSheet(QString("QLineEdit { background: rgba(255,255,255,140); color: %1; "
                                      "border: 1px dashed %1; border-radius: 2px; padding: 0 2px; }")
                                  .arg(c.name()));
    m_textEdit->setPlaceholderText("Введите текст");
    const QPoint wp = (pt * scale()).toPoint();
    m_textEdit->move(wp - QPoint(3, 1));
    m_textEdit->resize(qMax(160, width() - wp.x() - 4), m_textEdit->sizeHint().height());
    m_textEdit->show();
    m_textEdit->setFocus();
    connect(m_textEdit, &QLineEdit::returnPressed, this, &Canvas::commitText);
    connect(m_textEdit, &QLineEdit::editingFinished, this, &Canvas::commitText);
}

void Canvas::commitText() {
    if (!m_textEdit) return;
    QLineEdit *ed = m_textEdit;
    m_textEdit = nullptr;
    const QString text = ed->text();
    ed->hide();
    ed->deleteLater();
    if (text.trimmed().isEmpty()) return;
    pushUndo();
    Item it;
    it.type = Tool::Text;
    it.color = toolColor(Tool::Text);
    it.width = toolWidth(Tool::Text);
    it.pts = {m_textPos};
    it.text = text;
    m_items.push_back(it);
    update();
    emit changed();
}
