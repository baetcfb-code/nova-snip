#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QRect>
#include <QStringList>
#include <QVector>

class QWidget;
class QLabel;
class QToolButton;
class QProcess;
class QTimer;

// Запись выбранной области экрана в видео через FFmpeg.
// Пауза делит запись на части, при остановке они склеиваются в один файл.
class Recorder : public QObject {
    Q_OBJECT
public:
    Recorder(const QRect &pixels, const QRect &logical, QObject *parent = nullptr);
    ~Recorder() override;
    void show();

signals:
    void finished(const QString &path);  // путь пустой, если запись отменили или удалили
    void failed(const QString &message);

private:
    enum State { Idle, Recording, Paused, Finishing };

    void start();
    void startSegment();
    void pause();
    void resume();
    void stop();
    void discard();
    void finalize();
    void cleanupUi();
    void tick();
    void updateUi();
    qint64 elapsedMs() const;

    QRect m_px, m_log;
    State m_state = Idle;
    bool m_discard = false;
    bool m_stopAfterSegment = false;

    QVector<QWidget *> m_frame;
    QWidget *m_bar = nullptr;
    QToolButton *m_startBtn = nullptr;
    QToolButton *m_pauseBtn = nullptr;
    QToolButton *m_stopBtn = nullptr;
    QToolButton *m_trashBtn = nullptr;
    QToolButton *m_micBtn = nullptr;
    QToolButton *m_sysBtn = nullptr;
    QToolButton *m_closeBtn = nullptr;
    QLabel *m_dot = nullptr;
    QLabel *m_time = nullptr;

    QProcess *m_ff = nullptr;
    QTimer *m_timer = nullptr;
    QElapsedTimer m_clock;
    qint64 m_doneMs = 0;
    QString m_workDir;
    QStringList m_segments;
    QString m_out;
    QString m_log2;
};
