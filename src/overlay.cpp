#include "overlay.h"

#include <QFrame>
#include "icons.h"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QToolButton>

Overlay::Overlay(const QImage &shot, const QVector<XWin> &windows, int mode, bool video)
    : QWidget(nullptr,
              Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::X11BypassWindowManagerHint),
      m_shot(shot), m_windows(windows), m_mode(mode), m_video(video) {
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_QuitOnClose, false);
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    setGeometry(Common::virtualGeometry());

    // Панель режимов сверху по центру, как в Windows.
    m_bar = new QWidget(this);
    m_bar->setObjectName("bar");
    m_bar->setAttribute(Qt::WA_StyledBackground);
    m_bar->setCursor(Qt::ArrowCursor);
    auto *lay = new QHBoxLayout(m_bar);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->setSpacing(2);

    // Переключатель «Снимок / Запись», как на панели Windows 11.
    auto *seg = new QWidget(m_bar);
    seg->setObjectName("seg");
    seg->setAttribute(Qt::WA_StyledBackground);
    auto *segLay = new QHBoxLayout(seg);
    segLay->setContentsMargins(3, 3, 3, 3);
    segLay->setSpacing(2);
    auto *photo = new QToolButton(seg);
    photo->setIcon(Icons::get("camera"));
    photo->setIconSize(QSize(20, 20));
    photo->setToolTip("Снимок");
    photo->setCheckable(true);
    auto *rec = new QToolButton(seg);
    rec->setIcon(Icons::get("video"));
    rec->setIconSize(QSize(20, 20));
    rec->setToolTip("Запись экрана");
    rec->setCheckable(true);
    photo->setAutoExclusive(true);
    rec->setAutoExclusive(true);
    (m_video ? rec : photo)->setChecked(true);
    segLay->addWidget(photo);
    segLay->addWidget(rec);
    lay->addWidget(seg);
    auto *sep0 = new QFrame(m_bar);
    sep0->setObjectName("sep");
    sep0->setFixedWidth(9);
    lay->addWidget(sep0);
    auto switchKind = [this](bool video) {
        m_video = video;
        m_modeButtons[ModeFree]->setVisible(!video);  // видео — без произвольной формы
        if (video && m_mode == ModeFree) {
            m_mode = ModeRect;
            for (int i = 0; i < m_modeButtons.size(); ++i) m_modeButtons[i]->setChecked(i == m_mode);
        }
        m_dragging = false;
        placeBar();
        update();
    };
    connect(photo, &QToolButton::clicked, this, [switchKind] { switchKind(false); });
    connect(rec, &QToolButton::clicked, this, [switchKind] { switchKind(true); });

    // Порядок как в Windows: прямоугольник, окно, весь экран, произвольная форма.
    m_modeButtons.resize(4);
    const QList<QPair<int, QString>> modes = {{ModeRect, "rect"}, {ModeWindow, "window"}, {ModeFull, "full"}, {ModeFree, "free"}};
    for (const auto &m : modes) {
        const int i = m.first;
        auto *b = new QToolButton(m_bar);
        b->setIcon(Icons::get(m.second));
        b->setIconSize(QSize(22, 22));
        b->setToolTip(Common::modeName(i));
        b->setCheckable(true);
        // Видео нельзя записывать в произвольной форме.
        if (m_video && i == ModeFree) b->setVisible(false);
        connect(b, &QToolButton::clicked, this, [this, i] { setMode(i); });
        lay->addWidget(b);
        m_modeButtons[i] = b;
    }
    auto *sep = new QFrame(m_bar);
    sep->setObjectName("sep");
    sep->setFixedWidth(9);
    lay->addWidget(sep);
    auto *close = new QToolButton(m_bar);
    close->setIcon(Icons::get("close"));
    close->setIconSize(QSize(18, 18));
    close->setToolTip("Отмена (Esc)");
    connect(close, &QToolButton::clicked, this, [this] {
        m_done = true;
        emit canceled();
        this->close();
    });
    lay->addWidget(close);

    if (m_video && m_mode == ModeFree) m_mode = ModeRect;
    if (m_mode < 0 || m_mode > ModeFull) m_mode = ModeRect;
    for (int i = 0; i < m_modeButtons.size(); ++i) m_modeButtons[i]->setChecked(i == m_mode);
    placeBar();
}

Overlay::~Overlay() {
    releaseKeyboard();
}

void Overlay::placeBar() {
    m_bar->adjustSize();
    m_bar->move((width() - m_bar->width()) / 2, 16);
}

void Overlay::showEvent(QShowEvent *) {
    placeBar();
    QTimer::singleShot(0, this, [this] {
        raise();
        activateWindow();
        grabKeyboard();
    });
}

void Overlay::setMode(int mode) {
    m_mode = mode;
    for (int i = 0; i < m_modeButtons.size(); ++i) m_modeButtons[i]->setChecked(i == mode);
    if (!m_video) Common::setSnipMode(mode);
    m_dragging = false;
    m_path = QPainterPath();
    if (mode == ModeFull) {
        finish(m_shot.rect());
        return;
    }
    update();
}

QRectF Overlay::toLogical(const QRect &px) const {
    const double f = double(width()) / m_shot.width();
    return QRectF(px.x() * f, px.y() * f, px.width() * f, px.height() * f);
}

QRect Overlay::toPixels(const QRectF &l) const {
    const double f = double(m_shot.width()) / width();
    QRect r = QRectF(l.x() * f, l.y() * f, l.width() * f, l.height() * f).toAlignedRect();
    return r.intersected(m_shot.rect());
}

int Overlay::windowAt(const QPoint &pos) const {
    for (int i = 0; i < m_windows.size(); ++i)
        if (toLogical(m_windows[i].rect).contains(pos)) return i;
    return -1;
}

void Overlay::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.drawImage(rect(), m_shot);

    QPainterPath dim;
    dim.addRect(rect());
    QPainterPath hole;
    QRectF frame;

    if (m_mode == ModeRect && m_dragging) {
        frame = QRectF(m_start, m_current).normalized();
        hole.addRect(frame);
    } else if (m_mode == ModeFree && m_dragging) {
        hole = m_path;
    } else if (m_mode == ModeWindow && m_hover >= 0) {
        frame = toLogical(m_windows[m_hover].rect).intersected(QRectF(rect()));
        hole.addRect(frame);
    }

    p.fillPath(dim.subtracted(hole), QColor(0, 0, 0, 120));

    if (!hole.isEmpty()) {
        p.setPen(QPen(QColor(255, 255, 255), 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawPath(hole);
    }
}

void Overlay::mousePressEvent(QMouseEvent *e) {
    if (e->button() == Qt::RightButton) {
        m_done = true;
        emit canceled();
        close();
        return;
    }
    if (e->button() != Qt::LeftButton) return;
    const QPoint pos = e->position().toPoint();
    if (m_mode == ModeRect || m_mode == ModeFree) {
        m_dragging = true;
        m_start = m_current = pos;
        m_path = QPainterPath(pos);
        update();
    }
}

void Overlay::mouseMoveEvent(QMouseEvent *e) {
    const QPoint pos = e->position().toPoint();
    if (m_mode == ModeWindow) {
        int h = windowAt(pos);
        if (h != m_hover) {
            m_hover = h;
            update();
        }
        return;
    }
    if (!m_dragging) return;
    m_current = pos;
    if (m_mode == ModeFree) m_path.lineTo(pos);
    update();
}

void Overlay::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton) return;
    const QPoint pos = e->position().toPoint();

    if (m_mode == ModeWindow) {
        int h = windowAt(pos);
        if (h >= 0) finish(m_windows[h].rect.intersected(m_shot.rect()));
        return;
    }
    if (!m_dragging) return;
    m_dragging = false;

    if (m_mode == ModeRect) {
        const QRect px = toPixels(QRectF(m_start, pos).normalized());
        if (px.width() < 3 || px.height() < 3) {
            update();
            return;
        }
        finish(px);
    } else if (m_mode == ModeFree) {
        m_path.closeSubpath();
        const QRect px = toPixels(m_path.boundingRect());
        if (px.width() < 3 || px.height() < 3) {
            m_path = QPainterPath();
            update();
            return;
        }
        QPainterPath path = m_path;
        finish(px, &path);
    }
}

void Overlay::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Escape) {
        m_done = true;
        emit canceled();
        close();
    }
}

void Overlay::finish(const QRect &px, const QPainterPath *freePath) {
    if (m_done || px.isEmpty()) return;
    m_done = true;
    hide();

    if (m_video) {
        emit regionSelected(px);
        close();
        return;
    }

    QImage out;
    if (freePath) {
        // Всё за пределами нарисованного контура делаем прозрачным.
        out = QImage(px.size(), QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        const double f = double(m_shot.width()) / width();
        QTransform t;
        t.translate(-px.x(), -px.y());
        t.scale(f, f);
        QPainter p(&out);
        p.setRenderHint(QPainter::Antialiasing);
        p.setClipPath(t.map(*freePath));
        p.drawImage(QPoint(0, 0), m_shot, px);
    } else {
        out = m_shot.copy(px);
    }
    emit snipped(out);
    close();
}
