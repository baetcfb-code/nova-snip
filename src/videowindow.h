#pragma once

#include <QWidget>

class QLabel;

// Окно после записи экрана: кадр из видео, длительность и действия
// (воспроизвести, сохранить как, копировать, показать в папке, удалить).
class VideoWindow : public QWidget {
    Q_OBJECT
public:
    explicit VideoWindow(const QString &path);

signals:
    void closed();

protected:
    void closeEvent(QCloseEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    bool eventFilter(QObject *obj, QEvent *e) override;

private:
    void loadPoster();
    void updatePoster();

    QString m_path;
    QPixmap m_poster;
    QLabel *m_image;
    QLabel *m_info;
};
