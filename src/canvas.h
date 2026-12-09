#pragma once

#include <QColor>
#include <QHash>
#include <QImage>
#include <QPainterPath>
#include <QVector>
#include <QWidget>

class QLineEdit;

enum class Tool { None, Pen, Marker, Eraser, Rect, Ellipse, Line, Arrow, Redact, Crop, TextSelect, Text };

// Один нарисованный элемент. Координаты в пикселях изображения.
struct Item {
    Tool type = Tool::Pen;
    QColor color;
    double width = 4;  // для текста — размер шрифта в пикселях
    QVector<QPointF> pts;
    QString text;
};

// Слово, найденное распознаванием текста.
struct OcrWord {
    QRect box;
    QString text;
    int block = 0, par = 0, line = 0;
    bool selected = false;
};

// Холст редактора: снимок и всё, что на нём нарисовано.
class Canvas : public QWidget {
    Q_OBJECT
public:
    explicit Canvas(QWidget *parent = nullptr);

    void setImage(const QImage &img);
    QImage render() const;  // итоговое изображение со всеми пометками
    bool isEmpty() const { return m_base.isNull(); }
    bool isModified() const { return m_modified; }
    void setModified(bool m) { m_modified = m; }

    void setTool(Tool t);
    Tool tool() const { return m_tool; }
    void setToolColor(Tool t, const QColor &c) { m_colors[int(t)] = c; }
    void setToolWidth(Tool t, double w) { m_widths[int(t)] = w; }
    QColor toolColor(Tool t) const { return m_colors.value(int(t), Qt::red); }
    double toolWidth(Tool t) const { return m_widths.value(int(t), 4); }

    double zoom() const { return m_zoom; }
    void setZoom(double z);
    void fitTo(const QSize &viewport);

    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    void undo();
    void redo();

    void setRuler(bool on);
    bool ruler() const { return m_rulerOn; }
    void setProtractor(bool on);
    bool protractor() const { return m_protOn; }
    void clearAll();  // «Стереть всё»
    void commitText();

    void applyCrop();
    void cancelCrop();

    void setOcrWords(const QVector<OcrWord> &words);
    void clearOcr();
    bool hasOcr() const { return !m_words.isEmpty(); }
    QString ocrText(bool onlySelected) const;
    bool hasSelectedWords() const;
    int quickRedact();

    QSize sizeHint() const override;

signals:
    void changed();
    void zoomChanged(double z);
    void selectionChanged();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;

private:
    struct State {
        QImage base;
        QVector<Item> items;
    };
    double scale() const;  // экранных единиц на пиксель изображения
    QPointF toImage(const QPointF &w) const;
    void pushUndo();
    void drawItem(QPainter &p, const Item &it) const;
    QPainterPath itemShape(const Item &it) const;
    void eraseAt(const QPointF &pt);
    void updateSize();

    // Линейка
    QRectF rulerLocalRect() const;
    QTransform rulerTransform() const;
    bool onRuler(const QPointF &imgPt) const;
    QPointF snapToRuler(const QPointF &imgPt) const;
    void drawRuler(QPainter &p) const;

    // Транспортир
    bool onProtractor(const QPointF &imgPt) const;
    void drawProtractor(QPainter &p) const;
    bool onGuide(const QPointF &imgPt) const { return onRuler(imgPt) || onProtractor(imgPt); }

    // Текст
    void startText(const QPointF &imgPt);
    QRectF textRect(const Item &it) const;

    // Обрезка
    int cropHandleAt(const QPointF &imgPt) const;
    void drawCrop(QPainter &p) const;

    QImage m_base;
    QVector<Item> m_items;
    QVector<State> m_undo, m_redo;
    bool m_modified = false;

    Tool m_tool = Tool::Pen;
    QHash<int, QColor> m_colors;
    QHash<int, double> m_widths;
    double m_zoom = 1.0;

    bool m_drawing = false;
    Item m_current;
    bool m_erasedThisDrag = false;

    bool m_rulerOn = false;
    QPointF m_rulerCenter;
    double m_rulerAngle = 0;
    bool m_movingRuler = false;
    QPointF m_rulerGrab;
    int m_snapEdge = 0;  // 0 — нет, -1 — верхний край линейки, 1 — нижний

    bool m_protOn = false;
    QPointF m_protCenter;
    double m_protRadius = 200;
    bool m_movingProt = false;
    bool m_snapCircle = false;

    QLineEdit *m_textEdit = nullptr;
    QPointF m_textPos;

    QRectF m_crop;
    int m_cropHandle = -1;
    QPointF m_cropGrab;
    QRectF m_cropStart;

    QVector<OcrWord> m_words;
    bool m_selecting = false;
    QPointF m_selStart, m_selEnd;
};
