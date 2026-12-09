#pragma once

#include <QColor>
#include <QImage>
#include <QRect>
#include <QString>
#include <QVector>

// Режимы снимка, как в «Ножницах» Windows.
enum SnipMode { ModeRect = 0, ModeFree = 1, ModeWindow = 2, ModeFull = 3 };

// Окно на экране: прямоугольник в пикселях экрана X11.
struct XWin {
    QRect rect;
    QString title;
};

namespace Common {

QString snapshotsDir();   // ~/Изображения/Снимки экрана
QString recordingsDir();  // ~/Видео/Записи экрана
QString timestampPath(const QString &dir, const QString &prefix, const QString &ext);

// Снимок всего экрана в реальных пикселях (без масштабирования).
QImage grabScreen();
// Прямоугольник всего рабочего стола в логических единицах Qt.
QRect virtualGeometry();
// Видимые окна текущего рабочего стола, сверху вниз (верхнее окно первым).
QVector<XWin> visibleWindows();

// Настройки
bool autoCopy();
void setAutoCopy(bool on);
bool autoSave();
void setAutoSave(bool on);
int snipMode();
void setSnipMode(int mode);
int delaySeconds();
void setDelaySeconds(int sec);
bool recordMic();
void setRecordMic(bool on);
bool recordSystem();
void setRecordSystem(bool on);

int theme();  // 0 — как в системе, 1 — светлая, 2 — тёмная
void setTheme(int t);
bool autoCopyEdits();  // копировать снимок в буфер после каждой правки
void setAutoCopyEdits(bool on);
bool askSaveEdits();  // спрашивать о сохранении изменённого снимка при закрытии
void setAskSaveEdits(bool on);
bool multiWindow();  // каждый снимок в новом окне
void setMultiWindow(bool on);
bool addBorder();  // рамка вокруг каждого снимка
void setAddBorder(bool on);
QColor borderColor();
void setBorderColor(const QColor &c);
int borderWidth();
void setBorderWidth(int px);

// Добавить рамку к снимку, если она включена в параметрах.
QImage withBorder(const QImage &img);

QString modeName(int mode);

}  // namespace Common
