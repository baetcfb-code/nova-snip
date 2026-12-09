#pragma once

#include <QWidget>

class QToolButton;

// Маленькое главное окно, как в Windows 11:
// [Снимок | Видео]  [+ Новый]  [режим ▾]  [задержка ▾]  [⋯]
class MainWindow : public QWidget {
    Q_OBJECT
public:
    MainWindow();
    bool videoMode() const;
    void refresh();

signals:
    void newRequested(bool video);
    void closed();
    void openFileRequested();
    void settingsRequested();

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    QToolButton *m_photo;
    QToolButton *m_video;
    QToolButton *m_mode;
    QToolButton *m_delay;
};
