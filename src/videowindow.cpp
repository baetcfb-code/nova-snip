#include "videowindow.h"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QProcess>
#include <QScreen>
#include <QStandardPaths>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include "icons.h"
#include "style.h"

namespace {
QToolButton *actionBtn(const QString &icon, const QString &tip) {
    auto *b = new QToolButton;
    b->setIcon(Icons::get(icon));
    b->setIconSize(QSize(20, 20));
    b->setToolTip(tip);
    return b;
}
}  // namespace

VideoWindow::VideoWindow(const QString &path) : m_path(path) {
    setObjectName("main");
    setAttribute(Qt::WA_StyledBackground);
    setWindowTitle(QFileInfo(path).fileName());
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_QuitOnClose, false);

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    // Панель, как в редакторе Windows 11 после записи.
    auto *bar = new QWidget;
    bar->setObjectName("toolbar");
    bar->setAttribute(Qt::WA_StyledBackground);
    auto *lay = new QHBoxLayout(bar);
    lay->setContentsMargins(10, 8, 10, 8);
    lay->setSpacing(2);

    auto *play = new QToolButton;
    play->setObjectName("accent");
    play->setText("Воспроизвести");
    play->setIcon(Icons::onAccent("play"));
    play->setIconSize(QSize(16, 16));
    play->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    play->setMinimumWidth(play->fontMetrics().horizontalAdvance("Воспроизвести") + 56);
    connect(play, &QToolButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(m_path)); });
    lay->addWidget(play);
    lay->addSpacing(8);
    m_info = new QLabel;
    m_info->setObjectName("muted");
    lay->addWidget(m_info);
    lay->addStretch();

    auto *save = actionBtn("save", "Сохранить как (Ctrl+S)");
    save->setShortcut(QKeySequence::Save);
    connect(save, &QToolButton::clicked, this, [this] {
        const QString to = QFileDialog::getSaveFileName(this, "Сохранить запись как", m_path, "Видео MP4 (*.mp4)");
        if (to.isEmpty() || to == m_path) return;
        QFile::remove(to);
        if (QFile::copy(m_path, to)) {
            QFile::remove(m_path);
            m_path = to;
            setWindowTitle(QFileInfo(to).fileName());
        } else {
            QMessageBox::warning(this, "Nova Snip", "Не удалось сохранить файл:\n" + to);
        }
    });
    auto *copy = actionBtn("copy", "Копировать файл (Ctrl+C) — его можно вставить в папку или чат");
    copy->setShortcut(QKeySequence::Copy);
    connect(copy, &QToolButton::clicked, this, [this] {
        auto *mime = new QMimeData;
        mime->setUrls({QUrl::fromLocalFile(m_path)});
        mime->setText(m_path);
        QApplication::clipboard()->setMimeData(mime);
        m_info->setText(m_info->text().section(" · ", 0, 1) + " · скопировано");
    });
    auto *folder = actionBtn("folder", "Показать в папке");
    connect(folder, &QToolButton::clicked, this,
            [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_path).absolutePath())); });
    auto *trash = actionBtn("trash", "Удалить запись");
    connect(trash, &QToolButton::clicked, this, [this] {
        if (QMessageBox::question(this, "Nova Snip", "Удалить эту запись? Файл будет удалён без возможности восстановления.") !=
            QMessageBox::Yes)
            return;
        QFile::remove(m_path);
        close();
    });
    lay->addWidget(save);
    lay->addWidget(copy);
    lay->addWidget(folder);
    lay->addWidget(trash);
    v->addWidget(bar);

    auto *line = new QFrame;
    line->setObjectName("hline");
    line->setFixedHeight(1);
    v->addWidget(line);

    // Кадр из видео с кнопкой воспроизведения поверх.
    auto *area = new QWidget;
    area->setObjectName("canvasArea");
    area->setAutoFillBackground(true);
    auto *al = new QVBoxLayout(area);
    al->setContentsMargins(24, 24, 24, 24);
    m_image = new QLabel;
    m_image->setAlignment(Qt::AlignCenter);
    m_image->setCursor(Qt::PointingHandCursor);
    m_image->setToolTip("Воспроизвести");
    m_image->installEventFilter(this);
    m_image->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    m_image->setMinimumSize(200, 120);
    al->addWidget(m_image);
    v->addWidget(area, 1);

    QPalette pal = area->palette();
    pal.setColor(QPalette::Window, Style::isDark() ? QColor("#1c1c1c") : QColor("#ededed"));
    area->setPalette(pal);

    const QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
    resize(qMin(960, avail.width() * 7 / 10), qMin(640, avail.height() * 7 / 10));
    move(avail.center() - rect().center());
    loadPoster();
}

void VideoWindow::loadPoster() {
    // Длительность и размер — через ffprobe, кадр — через ffmpeg.
    QProcess probe;
    probe.start("ffprobe", {"-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height:format=duration",
                            "-of", "default=noprint_wrappers=1", m_path});
    probe.waitForFinished(5000);
    const QString out = QString::fromUtf8(probe.readAllStandardOutput());
    double dur = 0;
    QString w, h;
    for (const QString &line : out.split('\n')) {
        if (line.startsWith("duration=")) dur = line.mid(9).toDouble();
        if (line.startsWith("width=")) w = line.mid(6);
        if (line.startsWith("height=")) h = line.mid(7);
    }
    const int s = qRound(dur);
    const double mb = QFileInfo(m_path).size() / 1048576.0;
    m_info->setText(QString("%1:%2 · %3×%4 · %5 МБ")
                        .arg(s / 60)
                        .arg(s % 60, 2, 10, QChar('0'))
                        .arg(w, h)
                        .arg(mb, 0, 'f', 1));

    const QString poster = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/poster.png";
    QDir().mkpath(QFileInfo(poster).absolutePath());
    QProcess ff;
    ff.start("ffmpeg", {"-hide_banner", "-loglevel", "error", "-y", "-ss", QString::number(qMin(0.5, dur / 2)), "-i",
                        m_path, "-frames:v", "1", poster});
    ff.waitForFinished(8000);
    m_poster = QPixmap(poster);
    QFile::remove(poster);
    updatePoster();
}

void VideoWindow::updatePoster() {
    if (m_poster.isNull()) {
        m_image->setText("Предпросмотр недоступен — нажмите «Воспроизвести»");
        return;
    }
    const double dpr = devicePixelRatioF();
    QSize box = m_image->size() * dpr;
    if (box.width() < 50) box = QSize(800, 450) * dpr;
    QPixmap pm = m_poster.scaled(box, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    // Значок воспроизведения в центре кадра.
    {
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        const double r = 34 * dpr;
        const QPointF c(pm.width() / 2.0, pm.height() / 2.0);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 140));
        p.drawEllipse(c, r, r);
        p.setBrush(Qt::white);
        p.drawPolygon(QPolygonF({c + QPointF(-10 * dpr, -15 * dpr), c + QPointF(16 * dpr, 0), c + QPointF(-10 * dpr, 15 * dpr)}));
    }
    pm.setDevicePixelRatio(dpr);
    m_image->setPixmap(pm);
}

void VideoWindow::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    updatePoster();
}

void VideoWindow::closeEvent(QCloseEvent *e) {
    QWidget::closeEvent(e);
    emit closed();
}

bool VideoWindow::eventFilter(QObject *obj, QEvent *e) {
    if (obj == m_image && e->type() == QEvent::MouseButtonRelease) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_path));
        return true;
    }
    return QWidget::eventFilter(obj, e);
}
