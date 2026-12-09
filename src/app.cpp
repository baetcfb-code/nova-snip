#include "app.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QFileInfo>
#include <QGuiApplication>
#include <QScreen>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QTimer>
#include <QUrl>

#include "common.h"
#include "editor.h"
#include "mainwindow.h"
#include "overlay.h"
#include "recorder.h"
#include "notifier.h"
#include "settingsdialog.h"
#include "videowindow.h"

#include <QFileDialog>

App::App() {
    // Пока снимок лежит в буфере обмена, программа не закрывается: иначе он пропадёт.
    // Как только в буфер скопируют что-то другое, она завершится сама.
    connect(QApplication::clipboard(), &QClipboard::dataChanged, this, [this] {
        if (m_waitingClipboard) maybeQuit();
    });
    connect(qApp, &QGuiApplication::lastWindowClosed, this, [this] {
        QTimer::singleShot(0, this, &App::maybeQuit);
    });
}

void App::maybeQuit() {
    if (m_busy || m_recorder || (m_notifier && m_notifier->onScreen())) return;
    if ((m_main && m_main->isVisible()) || anyEditorVisible() || (m_videoWin && m_videoWin->isVisible())) return;
    if (QApplication::clipboard()->ownsClipboard()) {
        m_waitingClipboard = true;
        return;
    }
    QTimer::singleShot(0, qApp, &QApplication::quit);
}

App::~App() {
    delete m_main;
    for (const QPointer<Editor> &e : m_editors) delete e.data();
}

bool App::anyEditorVisible() const {
    for (const QPointer<Editor> &e : m_editors)
        if (e && e->isVisible()) return true;
    return false;
}

Editor *App::editor() {
    m_editors.removeAll(nullptr);
    // «Несколько окон»: если редактор уже открыт, новый снимок — в новом окне.
    if (!m_editors.isEmpty()) {
        Editor *first = m_editors.first();
        if (!Common::multiWindow() || !first->isVisible()) {
            for (const QPointer<Editor> &e : m_editors)
                if (e && !e->isVisible()) return e;
            if (!Common::multiWindow()) return first;
        } else {
            for (const QPointer<Editor> &e : m_editors)
                if (e && !e->isVisible()) return e;
        }
    }
    auto *ed = new Editor;
    connect(ed, &Editor::newSnipRequested, this, [this] { capture(false); });
    connect(ed, &Editor::closed, this, [this] { QTimer::singleShot(0, this, &App::maybeQuit); });
    connect(ed, &Editor::openFileRequested, this, &App::openFileDialog);
    connect(ed, &Editor::settingsRequested, this, &App::showSettings);
    m_editors.push_back(ed);
    if (m_editors.size() > 1) {
        // Сдвигаем новое окно, чтобы оно не легло точно поверх предыдущего.
        ed->setProperty("cascade", (m_editors.size() - 1) * 28);
    }
    return ed;
}

void App::openFileDialog() {
    const QString path = QFileDialog::getOpenFileName(QApplication::activeWindow(), "Открыть файл",
                                                      Common::snapshotsDir(),
                                                      "Изображения (*.png *.jpg *.jpeg *.bmp *.gif *.webp)");
    if (path.isEmpty()) return;
    if (!openFile(path)) QMessageBox::warning(QApplication::activeWindow(), "Nova Snip", "Не удалось открыть файл:\n" + path);
}

void App::openVideo(const QString &path) {
    // Окно просмотра записи, как в Windows 11.
    auto *win = new VideoWindow(path);
    m_videoWin = win;
    connect(win, &VideoWindow::closed, this, [this] { QTimer::singleShot(0, this, &App::maybeQuit); });
    win->show();
    win->raise();
    win->activateWindow();
}

void App::showSettingsStandalone() {
    showSettings();
    QTimer::singleShot(0, this, &App::maybeQuit);
}

void App::showSettings() {
    SettingsDialog dlg(QApplication::activeWindow());
    dlg.setAttribute(Qt::WA_QuitOnClose, false);
    dlg.exec();
}

void App::showMain() {
    if (!m_main) {
        m_main = new MainWindow;
        connect(m_main, &MainWindow::newRequested, this, [this](bool video) { capture(video); });
        connect(m_main, &MainWindow::closed, this, [this] { QTimer::singleShot(0, this, &App::maybeQuit); });
        connect(m_main, &MainWindow::openFileRequested, this, &App::openFileDialog);
        connect(m_main, &MainWindow::settingsRequested, this, &App::showSettings);
    }
    m_main->refresh();
    if (!m_main->isVisible()) {
        // Как в Windows: окно вверху по центру экрана.
        const QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
        m_main->move(avail.center().x() - m_main->width() / 2, avail.top() + avail.height() / 12);
    }
    m_main->show();
    m_main->raise();
    m_main->activateWindow();
}

bool App::openFile(const QString &path) {
    const QImage img(path);
    if (img.isNull()) return false;
    Editor *ed = editor();
    ed->setImage(img, path);
    ed->show();
    ed->raise();
    ed->activateWindow();
    return true;
}

void App::capture(bool video, bool quick) {
    if (m_busy) return;
    m_busy = true;
    m_quick = quick;
    m_waitingClipboard = false;

    // Прячем свои окна, чтобы они не попали на снимок.
    m_hidden.clear();
    QList<QWidget *> mine = {m_main};
    for (const QPointer<Editor> &e : m_editors) mine << e.data();
    for (QWidget *w : mine) {
        if (w && w->isVisible()) {
            m_hidden.push_back(w);
            w->hide();
        }
    }
    const int delay = video ? 0 : Common::delaySeconds();
    // Небольшая пауза, чтобы окна успели исчезнуть с экрана.
    QTimer::singleShot(delay * 1000 + 350, this, [this, video] {
        const QImage shot = Common::grabScreen();
        if (shot.isNull()) {
            m_busy = false;
            QMessageBox::warning(nullptr, "Nova Snip", "Не удалось сделать снимок экрана.");
            restoreOrQuit();
            return;
        }
        m_shotWidth = shot.width();
        const int mode = video ? ModeRect : Common::snipMode();
        auto *ov = new Overlay(shot, Common::visibleWindows(), mode, video);
        connect(ov, &Overlay::snipped, this, &App::onSnipped);
        connect(ov, &Overlay::regionSelected, this, &App::onRegion);
        connect(ov, &Overlay::canceled, this, &App::onCanceled);
        ov->show();
    });
}

void App::onSnipped(const QImage &raw) {
    m_busy = false;
    const QImage img = Common::withBorder(raw);
    if (Common::autoCopy()) QApplication::clipboard()->setImage(img);
    QString path;
    if (Common::autoSave()) {
        path = Common::timestampPath(Common::snapshotsDir(), "Снимок экрана", "png");
        if (!img.save(path)) path.clear();
    }
    m_hidden.clear();

    if (m_quick) {
        // Как Win+Shift+S в Windows: системное уведомление, редактор — по щелчку на нём.
        m_lastImage = img;
        m_lastPath = path;
        if (!m_notifier) {
            m_notifier = new Notifier(this);
            connect(m_notifier, &Notifier::activated, this, [this] {
                Editor *ed = editor();
                ed->setImage(m_lastImage, m_lastPath);
                ed->show();
                ed->raise();
                ed->activateWindow();
            });
            connect(m_notifier, &Notifier::finished, this, [this] { QTimer::singleShot(0, this, &App::maybeQuit); });
        }
        const QString title = Common::autoCopy() ? "Снимок скопирован в буфер обмена" : "Снимок готов";
        if (m_notifier->show(title, "Нажмите, чтобы добавить пометки и поделиться")) return;
        // Если служба уведомлений недоступна, просто открываем редактор.
    }
    Editor *ed = editor();
    ed->setImage(img, path);
    ed->show();
    ed->raise();
    ed->activateWindow();
}

void App::onCanceled() {
    m_busy = false;
    restoreOrQuit();
}

void App::restoreOrQuit() {
    bool shown = false;
    for (const QPointer<QWidget> &w : m_hidden) {
        if (w) {
            w->show();
            w->raise();
            w->activateWindow();
            shown = true;
        }
    }
    m_hidden.clear();
    if (!shown) maybeQuit();
}

void App::onRegion(const QRect &px) {
    const QRect vg = Common::virtualGeometry();
    const double f = double(vg.width()) / m_shotWidth;
    const QRect logical = QRectF(vg.x() + px.x() * f, vg.y() + px.y() * f, px.width() * f, px.height() * f).toAlignedRect();
    m_recorder = new Recorder(px, logical, this);
    connect(m_recorder, &Recorder::finished, this, &App::recordingDone);
    connect(m_recorder, &Recorder::failed, this, [this](const QString &msg) {
        QMessageBox box(QMessageBox::Warning, "Nova Snip", msg);
        box.setAttribute(Qt::WA_QuitOnClose, false);
        box.exec();
        if (m_recorder) m_recorder->deleteLater();
        m_recorder = nullptr;
        m_busy = false;
        restoreOrQuit();
    });
    m_recorder->show();
}

void App::recordingDone(const QString &path) {
    if (m_recorder) m_recorder->deleteLater();
    m_recorder = nullptr;
    m_busy = false;
    if (path.isEmpty()) {
        restoreOrQuit();
        return;
    }
    // Файл в буфер обмена: его можно вставить в папку или мессенджер.
    auto *mime = new QMimeData;
    mime->setUrls({QUrl::fromLocalFile(path)});
    mime->setText(path);
    QApplication::clipboard()->setMimeData(mime);

    m_hidden.clear();
    openVideo(path);

}
