#pragma once

#include <QMainWindow>

#include "canvas.h"

class QLabel;
class QScrollArea;
class QToolButton;
class QButtonGroup;
class QComboBox;
class QWidget;
class QProcess;
class QTimer;

// Окно со снимком: рисование, обрезка, распознавание текста, сохранение.
class Editor : public QMainWindow {
    Q_OBJECT
public:
    Editor();
    void setImage(const QImage &img, const QString &savedPath);

signals:
    void newSnipRequested();
    void closed();
    void openFileRequested();
    void settingsRequested();

protected:
    void closeEvent(QCloseEvent *) override;
    void showEvent(QShowEvent *) override;

private:
    QToolButton *toolButton(const QString &icon, const QString &tip, Tool tool, bool withOptions);
    QWidget *optionsWidget(Tool tool, QToolButton *owner);
    void selectTool(Tool t);
    void updateActions();
    void updateZoomLabel();
    void updateModeButtons();
    bool saveAs();
    bool saveTo(const QString &path);
    void copy();
    void print();
    void openWith();
    void startOcr();
    void finishOcr();
    void closeOcr();
    void enterCrop();
    void leaveCrop(bool apply);

    Canvas *m_canvas;
    QScrollArea *m_scroll;
    QButtonGroup *m_tools;
    QToolButton *m_shapesBtn = nullptr;
    QToolButton *m_rulerBtn = nullptr;
    QToolButton *m_cropBtn = nullptr;
    QToolButton *m_textBtn = nullptr;
    QToolButton *m_undoBtn = nullptr;
    QToolButton *m_redoBtn = nullptr;
    QToolButton *m_zoomBtn = nullptr;
    QToolButton *m_modeBtn = nullptr;
    QToolButton *m_delayBtn = nullptr;

    QWidget *m_cropBar = nullptr;
    QWidget *m_ocrBar = nullptr;
    QLabel *m_ocrLabel = nullptr;
    QProcess *m_ocrProc = nullptr;
    QString m_ocrTmp;

    Tool m_shapeTool = Tool::Rect;
    Tool m_toolBeforeCrop = Tool::Pen;
    QString m_savedPath;
    QTimer *m_copyTimer = nullptr;
    bool m_firstShow = true;
};
