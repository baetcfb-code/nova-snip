#pragma once

#include <QImage>
#include <QPainterPath>
#include <QVector>
#include <QWidget>

#include "common.h"

class QToolButton;

// Затемнённый экран с панелью режимов сверху: здесь выбирают, что снять.
class Overlay : public QWidget {
    Q_OBJECT
public:
    Overlay(const QImage &shot, const QVector<XWin> &windows, int mode, bool video);
    ~Overlay() override;

signals:
    void snipped(const QImage &image);       // для снимка
    void regionSelected(const QRect &pixels); // для записи видео
    void canceled();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void showEvent(QShowEvent *) override;

private:
    void setMode(int mode);
    void finish(const QRect &pixels, const QPainterPath *freePath = nullptr);
    QRectF toLogical(const QRect &pixels) const;
    QRect toPixels(const QRectF &logical) const;
    int windowAt(const QPoint &logicalPos) const;
    void placeBar();

    QImage m_shot;
    QVector<XWin> m_windows;
    int m_mode;
    bool m_video;
    bool m_done = false;

    bool m_dragging = false;
    QPoint m_start, m_current;
    QPainterPath m_path;
    int m_hover = -1;

    QWidget *m_bar = nullptr;
    QVector<QToolButton *> m_modeButtons;
};
