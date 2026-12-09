#include "mainwindow.h"

#include <QAction>
#include <QActionGroup>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QMenu>
#include <QMessageBox>
#include <QToolButton>
#include <QUrl>

#include "common.h"
#include "icons.h"
#include "settingsdialog.h"
#include "style.h"

namespace {
const char *modeIcon(int mode) {
    static const char *icons[] = {"rect", "free", "window", "full"};
    return icons[qBound(0, mode, 3)];
}
}  // namespace

MainWindow::MainWindow() {
    setObjectName("main");
    setAttribute(Qt::WA_StyledBackground);
    setWindowTitle("Nova Snip");
    
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(12, 10, 12, 10);
    row->setSpacing(4);

    // Переключатель «Снимок / Видео»
    auto *seg = new QWidget;
    seg->setObjectName("seg");
    seg->setAttribute(Qt::WA_StyledBackground);
    auto *segLay = new QHBoxLayout(seg);
    segLay->setContentsMargins(3, 3, 3, 3);
    segLay->setSpacing(2);
    m_photo = new QToolButton;
    m_photo->setIcon(Icons::get("camera"));
    m_photo->setIconSize(QSize(20, 20));
    m_photo->setCheckable(true);
    m_photo->setChecked(true);
    m_photo->setToolTip("Снимок экрана");
    m_video = new QToolButton;
    m_video->setIcon(Icons::get("video"));
    m_video->setIconSize(QSize(20, 20));
    m_video->setCheckable(true);
    m_video->setToolTip("Запись экрана");
    auto *group = new QButtonGroup(this);
    group->addButton(m_photo);
    group->addButton(m_video);
    segLay->addWidget(m_photo);
    segLay->addWidget(m_video);
    row->addWidget(seg);
    row->addSpacing(8);

    auto *newBtn = new QToolButton;
    newBtn->setText("Новый");
    newBtn->setIcon(Icons::onAccent("plus"));
    newBtn->setIconSize(QSize(18, 18));
    newBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    newBtn->setObjectName("accent");
    newBtn->setToolTip("Новый снимок (Ctrl+N)");
    connect(newBtn, &QToolButton::clicked, this, [this] { emit newRequested(videoMode()); });
    newBtn->setMinimumWidth(newBtn->fontMetrics().horizontalAdvance("Новый") + 58);
    row->addWidget(newBtn);
    row->addSpacing(4);

    // Режим снимка
    m_mode = new QToolButton;
    m_mode->setIconSize(QSize(20, 20));
    m_mode->setPopupMode(QToolButton::InstantPopup);
    m_mode->setObjectName("dropdown");
    {
        auto *menu = new QMenu(m_mode);
        auto *g = new QActionGroup(menu);
        for (int mode : {int(ModeRect), int(ModeWindow), int(ModeFull), int(ModeFree)}) {
            QAction *a = menu->addAction(Icons::get(modeIcon(mode)), Common::modeName(mode));
            a->setCheckable(true);
            a->setData(mode);
            g->addAction(a);
            connect(a, &QAction::triggered, this, [this, mode] {
                Common::setSnipMode(mode);
                refresh();
            });
        }
        m_mode->setMenu(menu);
    }
    row->addWidget(m_mode);

    // Задержка
    m_delay = new QToolButton;
    m_delay->setIcon(Icons::get("clock"));
    m_delay->setIconSize(QSize(20, 20));
    m_delay->setPopupMode(QToolButton::InstantPopup);
    m_delay->setObjectName("dropdown");
    {
        auto *menu = new QMenu(m_delay);
        auto *g = new QActionGroup(menu);
        const QList<QPair<QString, int>> delays = {{"Без задержки", 0}, {"Через 3 секунды", 3}, {"Через 5 секунд", 5}, {"Через 10 секунд", 10}};
        for (const auto &d : delays) {
            QAction *a = menu->addAction(d.first);
            a->setCheckable(true);
            a->setData(d.second);
            g->addAction(a);
            connect(a, &QAction::triggered, this, [this, d] {
                Common::setDelaySeconds(d.second);
                refresh();
            });
        }
        m_delay->setMenu(menu);
    }
    row->addWidget(m_delay);

    // Для видео режим выбирают прямо на экране, а задержки нет.
    connect(m_photo, &QToolButton::toggled, this, [this](bool photo) {
        m_mode->setEnabled(photo);
        m_delay->setEnabled(photo);
    });

    auto *more = new QToolButton;
    more->setIcon(Icons::get("more"));
    more->setIconSize(QSize(20, 20));
    more->setToolTip("Ещё");
    more->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(more);
    menu->addAction(Icons::get("file"), "Открыть файл…\tCtrl+O", this, [this] { emit openFileRequested(); });
    menu->addSeparator();
    menu->addAction(Icons::get("folder"), "Открыть папку снимков",
                    [] { QDesktopServices::openUrl(QUrl::fromLocalFile(Common::snapshotsDir())); });
    menu->addAction(Icons::get("folder"), "Открыть папку записей",
                    [] { QDesktopServices::openUrl(QUrl::fromLocalFile(Common::recordingsDir())); });
    menu->addSeparator();
    menu->addAction(Icons::get("settings"), "Параметры", this, [this] { emit settingsRequested(); });
    menu->addAction("О программе", this, [this] { showAboutNova(this); });
    more->setMenu(menu);
    row->addSpacing(8);
    row->addWidget(more);

    auto *openAction = new QAction(this);
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, [this] { emit openFileRequested(); });
    addAction(openAction);

    auto *newAction = new QAction(this);
    newAction->setShortcut(QKeySequence::New);
    connect(newAction, &QAction::triggered, this, [this] { emit newRequested(videoMode()); });
    addAction(newAction);

    refresh();
    setFixedSize(sizeHint());
}

bool MainWindow::videoMode() const {
    return m_video->isChecked();
}

void MainWindow::refresh() {
    const int mode = Common::snipMode();
    m_mode->setIcon(Icons::get(modeIcon(mode)));
    m_mode->setToolTip("Режим: " + Common::modeName(mode).toLower());
    for (QAction *a : m_mode->menu()->actions()) a->setChecked(a->data().toInt() == mode);

    const int delay = Common::delaySeconds();
    m_delay->setText(delay ? QString("%1 с").arg(delay) : QString());
    m_delay->setToolButtonStyle(delay ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
    m_delay->setToolTip(delay ? QString("Задержка: %1 с").arg(delay) : "Без задержки");
    for (QAction *a : m_delay->menu()->actions()) a->setChecked(a->data().toInt() == delay);
    setFixedSize(sizeHint());
}

void MainWindow::closeEvent(QCloseEvent *e) {
    QWidget::closeEvent(e);
    emit closed();
}
