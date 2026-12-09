#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

// Свои линейные иконки в духе Windows 11 (рисуются кодом, без файлов).
namespace Icons {
// name: plus, rect, free, window, full, clock, camera, video, pen, marker, eraser,
// shapes, redact, ruler, crop, text, undo, redo, zoomin, zoomout, fit, save, copy,
// more, close, print, folder, open, chevron, protractor, textTool, pause, play, stop, trash, settings, file
// Без цвета — иконка рисуется цветом текущей темы (светлой или тёмной).
QIcon get(const QString &name, const QColor &color = QColor());
// Иконка для синей кнопки: цвет текста на акценте (белый или чёрный по теме).
QIcon onAccent(const QString &name);
// Иконка инструмента с цветной полоской снизу (цвет ручки или маркера).
QIcon tool(const QString &name, const QColor &stripe);
}  // namespace Icons
