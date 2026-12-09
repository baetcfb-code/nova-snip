#include "editor.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPrintDialog>
#include <QPrinter>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidgetAction>

#include "common.h"
#include "icons.h"
#include "style.h"

namespace {

bool isShape(Tool t) {
    return t == Tool::Rect || t == Tool::Ellipse || t == Tool::Line || t == Tool::Arrow;
}

QFrame *separator() {
    auto *f = new QFrame;
    f->setFrameShape(QFrame::NoFrame);
    f->setObjectName("sep");
    f->setFixedWidth(13);
    return f;
}

}  // namespace

Editor::Editor() {
    setWindowTitle("Nova Snip");
        setAttribute(Qt::WA_QuitOnClose, true);

    auto *central = new QWidget;
    auto *vbox = new QVBoxLayout(central);
    vbox->setContentsMargins(0, 0, 0, 0);
    vbox->setSpacing(0);

    m_canvas = new Canvas;
    m_tools = new QButtonGroup(this);
    m_tools->setExclusive(true);

    auto iconBtn = [](const QString &icon, const QString &tip, bool checkable = false) {
        auto *b = new QToolButton;
        b->setIcon(Icons::get(icon));
        b->setIconSize(QSize(20, 20));
        b->setToolTip(tip);
        b->setCheckable(checkable);
        b->setAutoRaise(true);
        return b;
    };

    // ---------- Единая панель, как в Windows 11 ----------
    auto *bar = new QWidget;
    bar->setObjectName("toolbar");
    bar->setAttribute(Qt::WA_StyledBackground);
    auto *lay = new QHBoxLayout(bar);
    lay->setContentsMargins(10, 8, 10, 8);
    lay->setSpacing(2);

    // Слева: новый снимок, режим, задержка.
    auto *newBtn = new QToolButton;
    newBtn->setText("Новый");
    newBtn->setIcon(Icons::onAccent("plus"));
    newBtn->setIconSize(QSize(18, 18));
    newBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    newBtn->setObjectName("accent");
    newBtn->setToolTip("Новый снимок (Ctrl+N)");
    connect(newBtn, &QToolButton::clicked, this, &Editor::newSnipRequested);
    newBtn->setMinimumWidth(newBtn->fontMetrics().horizontalAdvance("Новый") + 58);
    lay->addWidget(newBtn);
    lay->addSpacing(4);

    m_modeBtn = iconBtn("rect", "Режим снимка");
    m_modeBtn->setPopupMode(QToolButton::InstantPopup);
    m_modeBtn->setObjectName("dropdown");
    {
        auto *menu = new QMenu(m_modeBtn);
        auto *group = new QActionGroup(menu);
        const QList<QPair<int, QString>> modes = {{ModeRect, "rect"}, {ModeWindow, "window"}, {ModeFull, "full"}, {ModeFree, "free"}};
        for (const auto &m : modes) {
            QAction *a = menu->addAction(Icons::get(m.second), Common::modeName(m.first));
            a->setCheckable(true);
            a->setData(m.first);
            group->addAction(a);
            connect(a, &QAction::triggered, this, [this, m] {
                Common::setSnipMode(m.first);
                updateModeButtons();
            });
        }
        m_modeBtn->setMenu(menu);
    }
    lay->addWidget(m_modeBtn);

    m_delayBtn = iconBtn("clock", "Задержка перед снимком");
    m_delayBtn->setPopupMode(QToolButton::InstantPopup);
    m_delayBtn->setObjectName("dropdown");
    m_delayBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    {
        auto *menu = new QMenu(m_delayBtn);
        auto *group = new QActionGroup(menu);
        const QList<QPair<QString, int>> delays = {{"Без задержки", 0}, {"Через 3 секунды", 3}, {"Через 5 секунд", 5}, {"Через 10 секунд", 10}};
        for (const auto &d : delays) {
            QAction *a = menu->addAction(d.first);
            a->setCheckable(true);
            a->setData(d.second);
            group->addAction(a);
            connect(a, &QAction::triggered, this, [this, d] {
                Common::setDelaySeconds(d.second);
                updateModeButtons();
            });
        }
        m_delayBtn->setMenu(menu);
    }
    lay->addWidget(m_delayBtn);
    lay->addStretch(1);

    // В центре: инструменты рисования.
    lay->addWidget(toolButton("pen", "Шариковая ручка", Tool::Pen, true));
    lay->addWidget(toolButton("marker", "Маркер", Tool::Marker, true));
    {
        auto *eraser = toolButton("eraser", "Ластик: стирает линии целиком", Tool::Eraser, false);
        auto *menu = new QMenu(eraser);
        menu->addAction(Icons::get("trash"), "Стереть всё", this, [this] { m_canvas->clearAll(); });
        eraser->setMenu(menu);
        eraser->setPopupMode(QToolButton::MenuButtonPopup);
        lay->addWidget(eraser);
    }

    m_shapesBtn = toolButton("shapes", "Фигуры", Tool::Rect, false);
    {
        auto *menu = new QMenu(m_shapesBtn);
        const QList<QPair<QString, Tool>> shapes = {{"Прямоугольник", Tool::Rect},
                                                     {"Овал", Tool::Ellipse},
                                                     {"Линия", Tool::Line},
                                                     {"Стрелка", Tool::Arrow}};
        auto *group = new QActionGroup(menu);
        for (const auto &s : shapes) {
            QAction *a = menu->addAction(s.first);
            a->setCheckable(true);
            a->setChecked(s.second == Tool::Rect);
            group->addAction(a);
            const Tool t = s.second;
            connect(a, &QAction::triggered, this, [this, t, s] {
                m_shapeTool = t;
                m_shapesBtn->setToolTip("Фигуры: " + s.first.toLower());
                m_shapesBtn->setChecked(true);
                selectTool(t);
            });
        }
        menu->addSeparator();
        auto *wa = new QWidgetAction(menu);
        wa->setDefaultWidget(optionsWidget(Tool::Rect, m_shapesBtn));
        menu->addAction(wa);
        m_shapesBtn->setMenu(menu);
        m_shapesBtn->setPopupMode(QToolButton::MenuButtonPopup);
        disconnect(m_shapesBtn, &QToolButton::clicked, nullptr, nullptr);
        connect(m_shapesBtn, &QToolButton::clicked, this, [this] { selectTool(m_shapeTool); });
    }
    lay->addWidget(m_shapesBtn);
    lay->addWidget(toolButton("redact", "Закрасить: скрыть личные данные", Tool::Redact, false));
    lay->addWidget(toolButton("textTool", "Текст: щёлкните по снимку и введите надпись", Tool::Text, true));
    lay->addWidget(separator());

    m_rulerBtn = iconBtn("ruler", "Линейка: двигайте мышью, вращайте колёсиком (Shift — по 15°)", true);
    {
        // Как в Windows: одна кнопка, в меню — линейка или транспортир.
        auto *menu = new QMenu(m_rulerBtn);
        auto *group = new QActionGroup(menu);
        auto *ruler = menu->addAction(Icons::get("ruler"), "Линейка");
        auto *prot = menu->addAction(Icons::get("protractor"), "Транспортир");
        ruler->setCheckable(true);
        prot->setCheckable(true);
        ruler->setChecked(true);
        group->addAction(ruler);
        group->addAction(prot);
        auto applyGuide = [this, prot] {
            const bool on = m_rulerBtn->isChecked();
            const bool useProt = prot->isChecked();
            m_canvas->setRuler(on && !useProt);
            m_canvas->setProtractor(on && useProt);
            m_rulerBtn->setIcon(Icons::get(useProt ? "protractor" : "ruler"));
            m_rulerBtn->setToolTip(useProt ? "Транспортир: двигайте мышью, колёсико — размер. Начните линию у края, чтобы рисовать дугу"
                                           : "Линейка: двигайте мышью, вращайте колёсиком (Shift — по 15°)");
        };
        connect(group, &QActionGroup::triggered, this, [this, applyGuide] {
            m_rulerBtn->setChecked(true);
            applyGuide();
        });
        connect(m_rulerBtn, &QToolButton::toggled, this, applyGuide);
        m_rulerBtn->setMenu(menu);
        m_rulerBtn->setPopupMode(QToolButton::MenuButtonPopup);
    }
    lay->addWidget(m_rulerBtn);

    m_cropBtn = iconBtn("crop", "Обрезать (Ctrl+R)", true);
    connect(m_cropBtn, &QToolButton::clicked, this, [this](bool on) {
        if (on)
            enterCrop();
        else
            leaveCrop(false);
    });
    lay->addWidget(m_cropBtn);

    m_textBtn = iconBtn("text", "Действия с текстом: распознать, скопировать, закрасить личные данные", true);
    connect(m_textBtn, &QToolButton::clicked, this, [this](bool on) {
        if (on)
            startOcr();
        else
            closeOcr();
    });
    lay->addWidget(m_textBtn);
    lay->addStretch(1);

    // Справа: отмена, масштаб, сохранение.
    m_undoBtn = iconBtn("undo", "Отменить (Ctrl+Z)");
    connect(m_undoBtn, &QToolButton::clicked, m_canvas, &Canvas::undo);
    m_redoBtn = iconBtn("redo", "Повторить (Ctrl+Y)");
    connect(m_redoBtn, &QToolButton::clicked, m_canvas, &Canvas::redo);
    lay->addWidget(m_undoBtn);
    lay->addWidget(m_redoBtn);
    lay->addWidget(separator());

    auto *zoomBtn = iconBtn("zoomin", "Масштаб");
    zoomBtn->setPopupMode(QToolButton::InstantPopup);
    zoomBtn->setObjectName("dropdown");
    zoomBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_zoomBtn = zoomBtn;
    zoomBtn->setMinimumWidth(zoomBtn->fontMetrics().horizontalAdvance("100%") + 52);
    {
        auto *menu = new QMenu(zoomBtn);
        menu->addAction(Icons::get("zoomin"), "Увеличить\tCtrl++", this, [this] { m_canvas->setZoom(m_canvas->zoom() * 1.25); });
        menu->addAction(Icons::get("zoomout"), "Уменьшить\tCtrl+−", this, [this] { m_canvas->setZoom(m_canvas->zoom() / 1.25); });
        menu->addAction(Icons::get("fit"), "По размеру окна\tCtrl+0", this,
                        [this] { m_canvas->fitTo(m_scroll->viewport()->size() - QSize(32, 32)); });
        menu->addAction("Реальный размер (100%)", this, [this] { m_canvas->setZoom(1.0); });
        zoomBtn->setMenu(menu);
    }
    lay->addWidget(zoomBtn);
    lay->addWidget(separator());

    auto *saveBtn = iconBtn("save", "Сохранить как (Ctrl+S)");
    connect(saveBtn, &QToolButton::clicked, this, &Editor::saveAs);
    auto *copyBtn = iconBtn("copy", "Копировать (Ctrl+C)");
    connect(copyBtn, &QToolButton::clicked, this, &Editor::copy);
    lay->addWidget(saveBtn);
    lay->addWidget(copyBtn);

    auto *more = iconBtn("more", "Ещё");
    more->setPopupMode(QToolButton::InstantPopup);
    auto *moreMenu = new QMenu(more);
    moreMenu->addAction(Icons::get("file"), "Открыть файл…\tCtrl+O", this, [this] { emit openFileRequested(); });
    moreMenu->addAction(Icons::get("open"), "Открыть в другой программе", this, &Editor::openWith);
    moreMenu->addAction(Icons::get("print"), "Печать…\tCtrl+P", this, &Editor::print);
    moreMenu->addSeparator();
    moreMenu->addAction(Icons::get("folder"), "Открыть папку снимков", this, [] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(Common::snapshotsDir()));
    });
    moreMenu->addAction(Icons::get("settings"), "Параметры", this, [this] { emit settingsRequested(); });
    more->setMenu(moreMenu);
    lay->addWidget(more);
    vbox->addWidget(bar);

    auto *line = new QFrame;
    line->setObjectName("hline");
    line->setFixedHeight(1);
    vbox->addWidget(line);

    // ---------- Панель обрезки ----------
    m_cropBar = new QWidget;
    m_cropBar->setObjectName("infobar");
    m_cropBar->setAttribute(Qt::WA_StyledBackground);
    {
        auto *l = new QHBoxLayout(m_cropBar);
        l->setContentsMargins(12, 6, 12, 6);
        l->addWidget(new QLabel("Перетащите углы или края рамки, затем нажмите «Применить» (Enter)."));
        l->addStretch();
        auto *apply = new QPushButton("Применить");
        apply->setObjectName("accentBtn");
        connect(apply, &QPushButton::clicked, this, [this] { leaveCrop(true); });
        auto *cancel = new QPushButton("Отмена");
        connect(cancel, &QPushButton::clicked, this, [this] { leaveCrop(false); });
        l->addWidget(apply);
        l->addWidget(cancel);
    }
    m_cropBar->hide();
    vbox->addWidget(m_cropBar);

    // ---------- Панель действий с текстом ----------
    m_ocrBar = new QWidget;
    m_ocrBar->setObjectName("infobar");
    m_ocrBar->setAttribute(Qt::WA_StyledBackground);
    {
        auto *l = new QHBoxLayout(m_ocrBar);
        l->setContentsMargins(12, 6, 12, 6);
        m_ocrLabel = new QLabel;
        l->addWidget(m_ocrLabel);
        l->addStretch();
        auto *copyText = new QPushButton("Копировать текст");
        copyText->setObjectName("accentBtn");
        connect(copyText, &QPushButton::clicked, this, [this] {
            const bool sel = m_canvas->hasSelectedWords();
            const QString t = m_canvas->ocrText(sel);
            QApplication::clipboard()->setText(t);
            m_ocrLabel->setText(sel ? "Выделенный текст скопирован." : "Весь текст скопирован.");
        });
        auto *redact = new QPushButton("Быстро закрасить");
        redact->setToolTip("Закрасить адреса почты и номера телефонов");
        connect(redact, &QPushButton::clicked, this, [this] {
            const int n = m_canvas->quickRedact();
            m_ocrLabel->setText(n ? QString("Закрашено: %1").arg(n)
                                  : "Почта и телефоны на снимке не найдены.");
        });
        auto *close = new QPushButton("Закрыть");
        connect(close, &QPushButton::clicked, this, &Editor::closeOcr);
        l->addWidget(copyText);
        l->addWidget(redact);
        l->addWidget(close);
    }
    m_ocrBar->hide();
    vbox->addWidget(m_ocrBar);

    // ---------- Холст ----------
    m_scroll = new QScrollArea;
    m_scroll->setObjectName("canvasArea");
    m_scroll->setWidget(m_canvas);
    m_scroll->setAlignment(Qt::AlignCenter);
    m_scroll->setFrameShape(QFrame::NoFrame);
    vbox->addWidget(m_scroll, 1);
    setCentralWidget(central);

    connect(m_canvas, &Canvas::changed, this, &Editor::updateActions);
    // «Автоматически копировать изменения»: обновляем буфер обмена после правок.
    m_copyTimer = new QTimer(this);
    m_copyTimer->setSingleShot(true);
    m_copyTimer->setInterval(400);
    connect(m_copyTimer, &QTimer::timeout, this, [this] {
        if (!m_canvas->isEmpty()) QApplication::clipboard()->setImage(m_canvas->render());
    });
    connect(m_canvas, &Canvas::changed, this, [this] {
        if (Common::autoCopyEdits() && m_canvas->isModified()) m_copyTimer->start();
    });
    connect(m_canvas, &Canvas::zoomChanged, this, &Editor::updateZoomLabel);
    connect(m_canvas, &Canvas::selectionChanged, this, [this] {
        if (m_canvas->hasSelectedWords()) m_ocrLabel->setText("Нажмите «Копировать текст» или Ctrl+C.");
    });

    // ---------- Горячие клавиши ----------
    auto shortcut = [this](const QKeySequence &k, auto fn) {
        auto *a = new QAction(this);
        a->setShortcut(k);
        a->setShortcutContext(Qt::WindowShortcut);
        connect(a, &QAction::triggered, this, fn);
        addAction(a);
    };
    shortcut(QKeySequence::New, [this] { emit newSnipRequested(); });
    shortcut(QKeySequence::Save, [this] { saveAs(); });
    shortcut(QKeySequence::Open, [this] { emit openFileRequested(); });
    shortcut(QKeySequence::Copy, [this] { copy(); });
    shortcut(QKeySequence::Undo, [this] { m_canvas->undo(); });
    shortcut(QKeySequence("Ctrl+Y"), [this] { m_canvas->redo(); });
    shortcut(QKeySequence("Ctrl+Shift+Z"), [this] { m_canvas->redo(); });
    shortcut(QKeySequence("Ctrl+R"), [this] {
        m_cropBtn->setChecked(true);
        enterCrop();
    });
    shortcut(QKeySequence("Ctrl+="), [this] { m_canvas->setZoom(m_canvas->zoom() * 1.25); });
    shortcut(QKeySequence("Ctrl++"), [this] { m_canvas->setZoom(m_canvas->zoom() * 1.25); });
    shortcut(QKeySequence("Ctrl+-"), [this] { m_canvas->setZoom(m_canvas->zoom() / 1.25); });
    shortcut(QKeySequence("Ctrl+0"), [this] { m_canvas->fitTo(m_scroll->viewport()->size() - QSize(24, 24)); });
    shortcut(QKeySequence(Qt::Key_Return), [this] {
        if (m_canvas->tool() == Tool::Crop) leaveCrop(true);
    });
    shortcut(QKeySequence(Qt::Key_Enter), [this] {
        if (m_canvas->tool() == Tool::Crop) leaveCrop(true);
    });
    shortcut(QKeySequence(Qt::Key_Escape), [this] {
        if (m_canvas->tool() == Tool::Crop) leaveCrop(false);
    });

    m_tools->buttons().first()->setChecked(true);
    selectTool(Tool::Pen);
    updateModeButtons();
    updateActions();
}

QToolButton *Editor::toolButton(const QString &icon, const QString &tip, Tool tool, bool withOptions) {
    auto *b = new QToolButton;
    b->setToolTip(tip);
    b->setCheckable(true);
    b->setAutoRaise(true);
    b->setIconSize(QSize(22, 22));
    b->setProperty("iconName", icon);
    m_tools->addButton(b);
    if (withOptions) {
        b->setIcon(Icons::tool(icon, m_canvas->toolColor(tool)));
        auto *menu = new QMenu(b);
        auto *wa = new QWidgetAction(menu);
        wa->setDefaultWidget(optionsWidget(tool, b));
        menu->addAction(wa);
        b->setMenu(menu);
        b->setPopupMode(QToolButton::MenuButtonPopup);
    } else {
        b->setIcon(Icons::get(icon));
    }
    connect(b, &QToolButton::clicked, this, [this, tool] { selectTool(tool); });
    return b;
}

QWidget *Editor::optionsWidget(Tool tool, QToolButton *owner) {
    auto *w = new QWidget;
    w->setObjectName("options");
    w->setAttribute(Qt::WA_StyledBackground);
    auto *grid = new QGridLayout(w);
    grid->setContentsMargins(10, 10, 10, 10);
    grid->setSpacing(6);

    // Палитра как в Windows 11: 24 цвета для ручки, фигур и текста, 6 — для маркера.
    QStringList names;
    if (tool == Tool::Marker)
        names = {"#FFE600", "#7CFC00", "#00E5FF", "#FF69B4", "#FF8C00", "#C77DFF"};
    else
        names = {"#000000", "#3F3F3F", "#7F7F7F", "#BFBFBF", "#E6E6E6", "#FFFFFF",
                 "#E81123", "#FF4343", "#FF8C00", "#FFB900", "#FFE600", "#BAD80A",
                 "#16C60C", "#00B294", "#00BCF2", "#0078D4", "#0063B1", "#8E8CD8",
                 "#5C2D91", "#B4009E", "#E3008C", "#FF7EB6", "#8B4513", "#C19A6B"};
    QList<QColor> colors;
    for (const QString &n : names) colors << QColor(n);
    const int cols = 6;

    const bool shape = isShape(tool);
    if (shape) owner->setIcon(Icons::tool(owner->property("iconName").toString(), m_canvas->toolColor(tool)));
    for (int i = 0; i < colors.size(); ++i) {
        auto *c = new QToolButton;
        c->setFixedSize(24, 24);
        c->setObjectName("swatch");
        c->setToolTip(colors[i].name().toUpper());
        c->setStyleSheet(QString("QToolButton#swatch { background: %1; border: 1px solid rgba(128,128,128,0.6); border-radius: 12px; padding: 0; }"
                                 "QToolButton#swatch:hover { border: 2px solid %2; }")
                             .arg(colors[i].name(), Style::accent().name()));
        const QColor col = colors[i];
        connect(c, &QToolButton::clicked, this, [this, tool, col, owner, shape] {
            if (shape) {
                for (Tool t : {Tool::Rect, Tool::Ellipse, Tool::Line, Tool::Arrow}) m_canvas->setToolColor(t, col);
            } else {
                m_canvas->setToolColor(tool, col);
            }
            owner->setIcon(Icons::tool(owner->property("iconName").toString(), col));
        });
        grid->addWidget(c, i / cols, i % cols);
    }
    const int rows = (colors.size() + cols - 1) / cols;
    auto *label = new QLabel(tool == Tool::Text ? "Размер текста" : "Толщина");
    grid->addWidget(label, rows, 0, 1, cols);
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setMinimumWidth(140);
    if (tool == Tool::Marker)
        slider->setRange(8, 80);
    else if (tool == Tool::Text)
        slider->setRange(12, 160);
    else
        slider->setRange(1, 40);
    slider->setValue(int(m_canvas->toolWidth(tool)));
    connect(slider, &QSlider::valueChanged, this, [this, tool, shape](int v) {
        if (shape) {
            for (Tool t : {Tool::Rect, Tool::Ellipse, Tool::Line, Tool::Arrow}) m_canvas->setToolWidth(t, v);
        } else {
            m_canvas->setToolWidth(tool, v);
        }
    });
    grid->addWidget(slider, rows + 1, 0, 1, cols);
    return w;
}

void Editor::selectTool(Tool t) {
    if (m_canvas->tool() == Tool::Crop) {
        m_cropBar->hide();
        m_cropBtn->setChecked(false);
    }
    m_canvas->setTool(t);
}

void Editor::updateActions() {
    m_undoBtn->setEnabled(m_canvas->canUndo());
    m_redoBtn->setEnabled(m_canvas->canRedo());
    updateZoomLabel();
}

void Editor::updateZoomLabel() {
    m_zoomBtn->setText(QString("%1%").arg(qRound(m_canvas->zoom() * 100)));
}

void Editor::updateModeButtons() {
    const int mode = Common::snipMode();
    static const char *icons[] = {"rect", "free", "window", "full"};
    m_modeBtn->setIcon(Icons::get(icons[qBound(0, mode, 3)]));
    m_modeBtn->setToolTip("Режим снимка: " + Common::modeName(mode).toLower());
    for (QAction *a : m_modeBtn->menu()->actions()) a->setChecked(a->data().toInt() == mode);
    const int delay = Common::delaySeconds();
    m_delayBtn->setText(delay ? QString("%1 с").arg(delay) : QString());
    m_delayBtn->setToolButtonStyle(delay ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
    m_delayBtn->setToolTip(delay ? QString("Задержка: %1 с").arg(delay) : "Без задержки");
    for (QAction *a : m_delayBtn->menu()->actions()) a->setChecked(a->data().toInt() == delay);
}

void Editor::setImage(const QImage &img, const QString &savedPath) {
    if (m_canvas->tool() == Tool::Crop) leaveCrop(false);
    closeOcr();
    m_canvas->setImage(img);
    m_savedPath = savedPath;
    updateModeButtons();

    // Размер окна под снимок, но не больше 85% экрана.
    QScreen *scr = screen() ? screen() : QGuiApplication::primaryScreen();
    const QRect avail = scr->availableGeometry();
    const double dpr = devicePixelRatioF();
    QSize want(int(img.width() / dpr) + 60, int(img.height() / dpr) + 150);
    want = want.boundedTo(QSize(avail.width() * 85 / 100, avail.height() * 85 / 100));
    want = want.expandedTo(QSize(820, 480));
    resize(want);
    const int cascade = property("cascade").toInt();
    move(avail.center() - QPoint(want.width() / 2, want.height() / 2) + QPoint(cascade, cascade));
    QTimer::singleShot(0, this, [this] {
        m_canvas->fitTo(m_scroll->viewport()->size() - QSize(24, 24));
        updateActions();
    });
}

void Editor::showEvent(QShowEvent *e) {
    QMainWindow::showEvent(e);
    if (m_firstShow) {
        m_firstShow = false;
        QTimer::singleShot(0, this, [this] { m_canvas->fitTo(m_scroll->viewport()->size() - QSize(24, 24)); });
    }
}

bool Editor::saveTo(const QString &path) {
    m_canvas->commitText();
    QImage img = m_canvas->render();
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == "jpg" || ext == "jpeg" || ext == "bmp") {
        QImage flat(img.size(), QImage::Format_RGB32);
        flat.fill(Qt::white);
        QPainter p(&flat);
        p.drawImage(0, 0, img);
        img = flat;
    }
    if (!img.save(path)) {
        QMessageBox::warning(this, "Nova Snip", "Не удалось сохранить файл:\n" + path);
        return false;
    }
    m_savedPath = path;
    m_canvas->setModified(false);
    return true;
}

bool Editor::saveAs() {
    m_canvas->commitText();
    const QString start = m_savedPath.isEmpty() ? Common::timestampPath(Common::snapshotsDir(), "Снимок экрана", "png")
                                                : m_savedPath;
    QString path = QFileDialog::getSaveFileName(this, "Сохранить как", start,
                                                "PNG (*.png);;JPEG (*.jpg);;BMP (*.bmp)");
    if (path.isEmpty()) return false;
    if (QFileInfo(path).suffix().isEmpty()) path += ".png";
    return saveTo(path);
}

void Editor::copy() {
    m_canvas->commitText();
    if (m_canvas->tool() == Tool::TextSelect && m_canvas->hasSelectedWords()) {
        QApplication::clipboard()->setText(m_canvas->ocrText(true));
        m_ocrLabel->setText("Выделенный текст скопирован.");
        return;
    }
    QApplication::clipboard()->setImage(m_canvas->render());
}

void Editor::print() {
    m_canvas->commitText();
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dlg(&printer, this);
    dlg.setWindowTitle("Печать снимка");
    if (dlg.exec() != QDialog::Accepted) return;
    const QImage img = m_canvas->render();
    QPainter p(&printer);
    const QRect page = p.viewport();
    QSize sz = img.size();
    sz.scale(page.size(), Qt::KeepAspectRatio);
    if (img.width() < page.width() && img.height() < page.height()) {
        // Небольшой снимок не растягиваем на весь лист.
        const double k = printer.resolution() / 96.0;
        sz = QSize(int(img.width() * k), int(img.height() * k)).boundedTo(sz);
    }
    p.drawImage(QRect(page.topLeft(), sz), img);
}

void Editor::openWith() {
    m_canvas->commitText();
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(dir);
    const QString path = dir + "/снимок.png";
    m_canvas->render().save(path);
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

// ---------- Распознавание текста ----------

void Editor::startOcr() {
    if (QStandardPaths::findExecutable("tesseract").isEmpty()) {
        QMessageBox::information(this, "Nova Snip",
                                 "Для распознавания текста нужна программа Tesseract.\n\n"
                                 "Установите её командой:\n"
                                 "sudo apt install tesseract-ocr tesseract-ocr-rus tesseract-ocr-eng");
        m_textBtn->setChecked(false);
        return;
    }
    if (m_ocrProc) return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(dir);
    m_ocrTmp = dir + "/ocr.png";
    QImage img = m_canvas->render();
    // Tesseract лучше читает мелкий текст, если снимок увеличить.
    if (img.width() < 2000) img = img.scaled(img.size() * 2, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    img.save(m_ocrTmp);
    const double back = double(m_canvas->render().width()) / img.width();

    m_ocrBar->show();
    m_ocrLabel->setText("Распознаю текст…");
    m_ocrProc = new QProcess(this);
    connect(m_ocrProc, &QProcess::finished, this, [this, back](int code, QProcess::ExitStatus) {
        const QString out = QString::fromUtf8(m_ocrProc->readAllStandardOutput());
        const QString err = QString::fromUtf8(m_ocrProc->readAllStandardError());
        m_ocrProc->deleteLater();
        m_ocrProc = nullptr;
        if (code != 0) {
            m_ocrLabel->setText("Не удалось распознать текст.");
            QMessageBox::warning(this, "Nova Snip", "Ошибка распознавания текста:\n" + err.right(600));
            return;
        }
        QVector<OcrWord> words;
        const QStringList lines = out.split('\n');
        for (int i = 1; i < lines.size(); ++i) {
            const QStringList c = lines[i].split('\t');
            if (c.size() < 12 || c[0] != "5") continue;
            const QString text = c[11].trimmed();
            if (text.isEmpty() || c[10].toDouble() < 0) continue;
            OcrWord w;
            w.block = c[2].toInt();
            w.par = c[3].toInt();
            w.line = c[4].toInt();
            w.box = QRect(qRound(c[6].toInt() * back), qRound(c[7].toInt() * back), qRound(c[8].toInt() * back),
                          qRound(c[9].toInt() * back));
            w.text = text;
            words.push_back(w);
        }
        m_canvas->setOcrWords(words);
        if (words.isEmpty()) {
            m_ocrLabel->setText("Текст на снимке не найден.");
            return;
        }
        m_tools->setExclusive(false);
        for (auto *b : m_tools->buttons()) b->setChecked(false);
        m_tools->setExclusive(true);
        m_canvas->setTool(Tool::TextSelect);
        m_ocrLabel->setText(QString("Найдено слов: %1. Выделите текст мышью или скопируйте весь.").arg(words.size()));
    });
    m_ocrProc->start("tesseract", {m_ocrTmp, "stdout", "-l", "rus+eng", "tsv"});
}

void Editor::closeOcr() {
    if (m_ocrProc) {
        m_ocrProc->kill();
        m_ocrProc->deleteLater();
        m_ocrProc = nullptr;
    }
    m_canvas->clearOcr();
    m_ocrBar->hide();
    m_textBtn->setChecked(false);
    if (m_canvas->tool() == Tool::TextSelect) {
        m_tools->buttons().first()->setChecked(true);
        m_canvas->setTool(Tool::Pen);
    }
}

// ---------- Обрезка ----------

void Editor::enterCrop() {
    if (m_canvas->tool() == Tool::Crop) return;
    m_toolBeforeCrop = m_canvas->tool();
    m_canvas->setTool(Tool::Crop);
    m_cropBtn->setChecked(true);
    m_cropBar->show();
}

void Editor::leaveCrop(bool apply) {
    if (m_canvas->tool() != Tool::Crop) return;
    if (apply) m_canvas->applyCrop();
    m_canvas->setTool(m_toolBeforeCrop == Tool::Crop ? Tool::Pen : m_toolBeforeCrop);
    m_cropBtn->setChecked(false);
    m_cropBar->hide();
    if (apply) QTimer::singleShot(0, this, [this] { m_canvas->fitTo(m_scroll->viewport()->size() - QSize(24, 24)); });
}

void Editor::closeEvent(QCloseEvent *e) {
    m_canvas->commitText();
    if (m_canvas->isModified() && Common::askSaveEdits()) {
        auto r = QMessageBox::question(this, "Nova Snip", "Сохранить изменения в снимке?",
                                       QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                       QMessageBox::Save);
        if (r == QMessageBox::Cancel) {
            e->ignore();
            return;
        }
        if (r == QMessageBox::Save) {
            const bool ok = m_savedPath.isEmpty() ? saveAs() : saveTo(m_savedPath);
            if (!ok) {
                e->ignore();
                return;
            }
        }
    }
    m_canvas->setModified(false);
    e->accept();
    emit closed();
}
