#include "recorder.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>
#include <QToolButton>
#include <QWidget>

#include "common.h"
#include "icons.h"
#include "style.h"

namespace {
QToolButton *barButton(const QString &icon, const QString &tip, bool checkable = false) {
    auto *b = new QToolButton;
    b->setIcon(Icons::get(icon));
    b->setIconSize(QSize(20, 20));
    b->setToolTip(tip);
    b->setCheckable(checkable);
    return b;
}
}  // namespace

Recorder::Recorder(const QRect &pixels, const QRect &logical, QObject *parent)
    : QObject(parent), m_px(pixels), m_log(logical) {
    // Видео в H.264 должно иметь чётные размеры.
    m_px.setWidth(m_px.width() & ~1);
    m_px.setHeight(m_px.height() & ~1);

    // Красная рамка вокруг области, снаружи, чтобы не попасть в запись.
    const int t = 2;
    const QRect r = m_log;
    const QRect sides[4] = {QRect(r.left() - t, r.top() - t, r.width() + 2 * t, t),
                            QRect(r.left() - t, r.bottom() + 1, r.width() + 2 * t, t),
                            QRect(r.left() - t, r.top(), t, r.height()),
                            QRect(r.right() + 1, r.top(), t, r.height())};
    for (const QRect &s : sides) {
        auto *w = new QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool |
                                           Qt::X11BypassWindowManagerHint | Qt::WindowTransparentForInput);
        w->setAttribute(Qt::WA_QuitOnClose, false);
        w->setAttribute(Qt::WA_ShowWithoutActivating);
        w->setAutoFillBackground(true);
        QPalette pal = w->palette();
        pal.setColor(QPalette::Window, QColor(0xe8, 0x11, 0x23));
        w->setPalette(pal);
        w->setGeometry(s);
        m_frame.push_back(w);
    }

    // Панель записи, как в Windows 11.
    m_bar = new QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    m_bar->setAttribute(Qt::WA_QuitOnClose, false);
    m_bar->setAttribute(Qt::WA_TranslucentBackground);
    auto *outer = new QHBoxLayout(m_bar);
    outer->setContentsMargins(0, 0, 0, 0);
    auto *panel = new QWidget;
    panel->setObjectName("recbar");
    panel->setAttribute(Qt::WA_StyledBackground);
    outer->addWidget(panel);
    auto *lay = new QHBoxLayout(panel);
    lay->setContentsMargins(8, 6, 8, 6);
    lay->setSpacing(4);

    m_startBtn = new QToolButton;
    m_startBtn->setObjectName("accent");
    m_startBtn->setText("Начать");
    m_startBtn->setIcon(Icons::onAccent("record"));
    m_startBtn->setIconSize(QSize(16, 16));
    m_startBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_startBtn->setMinimumWidth(m_startBtn->fontMetrics().horizontalAdvance("Начать") + 56);
    connect(m_startBtn, &QToolButton::clicked, this, &Recorder::start);
    lay->addWidget(m_startBtn);

    m_dot = new QLabel("●");
    m_dot->setObjectName("recdot");
    m_time = new QLabel("0:00:00");
    m_time->setObjectName("rectime");
    lay->addWidget(m_dot);
    lay->addWidget(m_time);

    m_pauseBtn = barButton("pause", "Пауза");
    connect(m_pauseBtn, &QToolButton::clicked, this, [this] {
        if (m_state == Recording)
            pause();
        else if (m_state == Paused)
            resume();
    });
    m_stopBtn = barButton("stop", "Остановить и сохранить");
    connect(m_stopBtn, &QToolButton::clicked, this, &Recorder::stop);
    m_trashBtn = barButton("trash", "Удалить запись");
    connect(m_trashBtn, &QToolButton::clicked, this, &Recorder::discard);
    lay->addWidget(m_pauseBtn);
    lay->addWidget(m_stopBtn);
    lay->addWidget(m_trashBtn);

    auto *sep = new QFrame;
    sep->setObjectName("sep");
    sep->setFixedWidth(9);
    lay->addWidget(sep);

    m_micBtn = barButton("mic", "Микрофон", true);
    m_micBtn->setChecked(Common::recordMic());
    connect(m_micBtn, &QToolButton::toggled, this, [this](bool on) {
        Common::setRecordMic(on);
        m_micBtn->setToolTip(on ? "Микрофон: включён" : "Микрофон: выключен");
    });
    m_sysBtn = barButton("speaker", "Звук компьютера", true);
    m_sysBtn->setChecked(Common::recordSystem());
    connect(m_sysBtn, &QToolButton::toggled, this, [this](bool on) {
        Common::setRecordSystem(on);
        m_sysBtn->setToolTip(on ? "Звук компьютера: включён" : "Звук компьютера: выключен");
    });
    lay->addWidget(m_micBtn);
    lay->addWidget(m_sysBtn);

    m_closeBtn = barButton("close", "Отмена");
    connect(m_closeBtn, &QToolButton::clicked, this, [this] {
        cleanupUi();
        emit finished(QString());
    });
    lay->addWidget(m_closeBtn);

    m_timer = new QTimer(this);
    m_timer->setInterval(250);
    connect(m_timer, &QTimer::timeout, this, &Recorder::tick);
    updateUi();
}

Recorder::~Recorder() {
    if (m_ff) {
        m_ff->disconnect(this);
        if (m_ff->state() != QProcess::NotRunning) {
            m_ff->write("q");
            m_ff->waitForFinished(5000);
        }
    }
    cleanupUi();
}

void Recorder::show() {
    for (QWidget *w : m_frame) w->show();
    m_bar->adjustSize();
    const QRect screen = Common::virtualGeometry();
    // Ширина панели меняется после «Начать», поэтому берём запас.
    const QSize bs = m_bar->sizeHint().expandedTo(QSize(360, 0));
    int x = m_log.center().x() - bs.width() / 2;
    x = qBound(screen.left() + 4, x, screen.right() - bs.width() - 4);
    int y = m_log.top() - bs.height() - 12;
    if (y < screen.top() + 4) y = m_log.bottom() + 12;
    if (y + bs.height() > screen.bottom() - 4) y = m_log.top() + 12;  // нет места: внутри области
    m_bar->move(x, y);
    m_bar->show();
    m_bar->raise();
    m_bar->activateWindow();
}

void Recorder::updateUi() {
    const bool idle = m_state == Idle;
    m_startBtn->setVisible(idle);
    m_dot->setVisible(!idle);
    m_time->setVisible(!idle);
    m_pauseBtn->setVisible(!idle);
    m_stopBtn->setVisible(!idle);
    m_trashBtn->setVisible(!idle);
    m_micBtn->setEnabled(idle);
    m_sysBtn->setEnabled(idle);
    m_closeBtn->setVisible(idle);
    const bool busy = m_state == Finishing;
    m_pauseBtn->setEnabled(!busy);
    m_stopBtn->setEnabled(!busy);
    m_trashBtn->setEnabled(!busy);
    m_pauseBtn->setIcon(Icons::get(m_state == Paused ? "play" : "pause"));
    m_pauseBtn->setToolTip(m_state == Paused ? "Продолжить" : "Пауза");
    m_dot->setStyleSheet(m_state == Recording ? "" : "color: #8a8a8a;");
    if (busy) m_time->setText("Сохранение…");
    m_bar->adjustSize();
}

qint64 Recorder::elapsedMs() const {
    return m_doneMs + (m_state == Recording ? m_clock.elapsed() : 0);
}

void Recorder::tick() {
    if (m_state == Finishing) return;
    const qint64 s = elapsedMs() / 1000;
    m_time->setText(QString("%1:%2:%3").arg(s / 3600).arg((s / 60) % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0')));
    // Во время паузы точка мигает.
    if (m_state == Paused) m_dot->setVisible(!m_dot->isVisible());
}

void Recorder::start() {
    if (QStandardPaths::findExecutable("ffmpeg").isEmpty()) {
        cleanupUi();
        emit failed("Для записи экрана нужна программа FFmpeg.\n\nУстановите её командой:\nsudo apt install ffmpeg");
        return;
    }
    m_workDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/rec-" +
                QString::number(QDateTime::currentMSecsSinceEpoch());
    QDir().mkpath(m_workDir);
    m_state = Recording;
    m_doneMs = 0;
    startSegment();
    m_timer->start();
    updateUi();
    tick();
}

void Recorder::startSegment() {
    const QString seg = QString("%1/part-%2.mkv").arg(m_workDir).arg(m_segments.size() + 1, 3, 10, QChar('0'));
    const QString display = qEnvironmentVariable("DISPLAY", ":0");
    QStringList args = {"-hide_banner", "-loglevel", "error", "-y",
                        "-f", "x11grab", "-framerate", "30", "-draw_mouse", "1",
                        "-video_size", QString("%1x%2").arg(m_px.width()).arg(m_px.height()),
                        "-i", QString("%1+%2,%3").arg(display).arg(m_px.x()).arg(m_px.y())};
    int audio = 0;
    if (m_micBtn->isChecked()) {
        args << "-thread_queue_size" << "1024" << "-f" << "pulse" << "-i" << "default";
        ++audio;
    }
    if (m_sysBtn->isChecked()) {
        args << "-thread_queue_size" << "1024" << "-f" << "pulse" << "-i" << "@DEFAULT_MONITOR@";
        ++audio;
    }
    if (audio == 2)
        args << "-filter_complex" << "[1:a][2:a]amix=inputs=2:duration=longest[a]" << "-map" << "0:v" << "-map" << "[a]";
    else if (audio == 1)
        args << "-map" << "0:v" << "-map" << "1:a";
    args << "-c:v" << "libx264" << "-preset" << "veryfast" << "-crf" << "23" << "-pix_fmt" << "yuv420p";
    if (audio) args << "-c:a" << "aac" << "-b:a" << "160k";
    args << seg;

    m_clock.start();
    m_ff = new QProcess(this);
    connect(m_ff, &QProcess::readyReadStandardError, this, [this] {
        m_log2 += QString::fromUtf8(m_ff->readAllStandardError());
        if (m_log2.size() > 4000) m_log2 = m_log2.right(4000);
    });
    connect(m_ff, &QProcess::finished, this, [this, seg](int, QProcess::ExitStatus) {
        m_ff->deleteLater();
        m_ff = nullptr;
        if (QFileInfo(seg).size() > 0) m_segments << seg;

        if (m_discard) {
            QDir(m_workDir).removeRecursively();
            cleanupUi();
            emit finished(QString());
            return;
        }
        if (m_state == Recording) {
            // FFmpeg завершился сам — это ошибка.
            QDir(m_workDir).removeRecursively();
            const QString log = m_log2;
            cleanupUi();
            emit failed("Запись остановилась с ошибкой.\n\n" + log.right(800));
            return;
        }
        if (m_stopAfterSegment) finalize();
    });
    m_ff->start("ffmpeg", args);
}

void Recorder::pause() {
    if (m_state != Recording || !m_ff) return;
    m_doneMs += m_clock.elapsed();
    m_state = Paused;
    m_ff->write("q");
    updateUi();
    tick();
}

void Recorder::resume() {
    if (m_state != Paused || m_ff) return;  // предыдущая часть ещё сохраняется
    m_state = Recording;
    startSegment();
    m_dot->setVisible(true);
    updateUi();
}

void Recorder::stop() {
    if (m_state == Recording && m_ff) {
        m_doneMs += m_clock.elapsed();
        m_state = Finishing;
        m_stopAfterSegment = true;
        m_ff->write("q");
    } else if (m_state == Paused) {
        m_state = Finishing;
        if (m_ff)
            m_stopAfterSegment = true;  // дождёмся сохранения последней части
        else
            finalize();
    }
    m_timer->stop();
    updateUi();
}

void Recorder::discard() {
    m_timer->stop();
    if (m_ff) {
        m_discard = true;
        m_ff->write("q");
        return;
    }
    QDir(m_workDir).removeRecursively();
    cleanupUi();
    emit finished(QString());
}

void Recorder::finalize() {
    if (m_segments.isEmpty()) {
        QDir(m_workDir).removeRecursively();
        const QString log = m_log2;
        cleanupUi();
        emit failed("Запись не получилась.\n\n" + log.right(800));
        return;
    }
    m_out = Common::timestampPath(Common::recordingsDir(), "Запись экрана", "mp4");
    const QString list = m_workDir + "/list.txt";
    QFile f(list);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream ts(&f);
        for (QString seg : m_segments) ts << "file '" << seg.replace("'", "'\\''") << "'\n";
    }
    f.close();
    auto *cat = new QProcess(this);
    connect(cat, &QProcess::finished, this, [this, cat](int code, QProcess::ExitStatus) {
        const QString err = QString::fromUtf8(cat->readAllStandardError());
        cat->deleteLater();
        QDir(m_workDir).removeRecursively();
        const QString out = m_out;
        cleanupUi();
        if (code == 0 && QFileInfo(out).size() > 0)
            emit finished(out);
        else
            emit failed("Не удалось сохранить запись.\n\n" + err.right(800));
    });
    cat->start("ffmpeg", {"-hide_banner", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", list,
                          "-c", "copy", "-movflags", "+faststart", m_out});
}

void Recorder::cleanupUi() {
    if (m_timer) m_timer->stop();
    for (QWidget *w : m_frame) {
        w->close();
        w->deleteLater();
    }
    m_frame.clear();
    if (m_bar) {
        m_bar->close();
        m_bar->deleteLater();
        m_bar = nullptr;
    }
}
