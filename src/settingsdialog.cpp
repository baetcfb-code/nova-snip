#include "settingsdialog.h"

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDesktopServices>
#include <QEnterEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

#include "common.h"
#include "style.h"

// ---------- Тумблер ----------

ToggleSwitch::ToggleSwitch(QWidget *parent) : QAbstractButton(parent) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFixedSize(sizeHint());
}

void ToggleSwitch::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    const double rad = r.height() / 2;
    const bool on = isChecked();
    if (on) {
        p.setPen(Qt::NoPen);
        QColor a = Style::accent();
        if (m_hover) a = a.lighter(110);
        p.setBrush(a);
    } else {
        p.setPen(QPen(Style::fgMuted(), 1));
        p.setBrush(m_hover ? QColor(Style::isDark() ? "#3a3a3a" : "#ededed") : Qt::transparent);
    }
    p.drawRoundedRect(r, rad, rad);
    const double d = m_hover ? 14 : 12;
    const QPointF c(on ? r.right() - rad : r.left() + rad, r.center().y());
    p.setPen(Qt::NoPen);
    p.setBrush(on ? Style::accentFg() : Style::fgMuted());
    p.drawEllipse(c, d / 2, d / 2);
}

void ToggleSwitch::enterEvent(QEnterEvent *) {
    m_hover = true;
    update();
}

void ToggleSwitch::leaveEvent(QEvent *) {
    m_hover = false;
    update();
}

// ---------- Окно параметров ----------

namespace {

ToggleSwitch *toggle(bool value, std::function<void(bool)> save) {
    auto *t = new ToggleSwitch;
    t->setChecked(value);
    QObject::connect(t, &ToggleSwitch::toggled, t, [save](bool on) { save(on); });
    return t;
}

QLabel *heading(const QString &text) {
    auto *l = new QLabel(text);
    l->setObjectName("h2");
    return l;
}

}  // namespace

QWidget *SettingsDialog::card(const QString &title, const QString &desc, QWidget *control) {
    auto *f = new QFrame;
    f->setObjectName("card");
    auto *lay = new QHBoxLayout(f);
    lay->setContentsMargins(16, 12, 16, 12);
    lay->setSpacing(16);
    auto *texts = new QVBoxLayout;
    texts->setSpacing(2);
    auto *t = new QLabel(title);
    t->setWordWrap(true);
    texts->addWidget(t);
    if (!desc.isEmpty()) {
        auto *d = new QLabel(desc);
        d->setObjectName("muted");
        d->setWordWrap(true);
        texts->addWidget(d);
    }
    lay->addLayout(texts, 1);
    if (control) lay->addWidget(control, 0, Qt::AlignVCenter);
    return f;
}

SettingsDialog::SettingsDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle("Параметры");
    setObjectName("main");
    setAttribute(Qt::WA_StyledBackground);
    resize(640, 720);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea;
    scroll->setObjectName("settingsArea");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll);

    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(28, 20, 28, 24);
    v->setSpacing(4);
    scroll->setWidget(page);

    auto *h1 = new QLabel("Параметры");
    h1->setObjectName("h1");
    v->addWidget(h1);
    v->addSpacing(8);

    // Клавиши
    v->addWidget(heading("Сочетание клавиш"));
    auto *keys = new QLabel("Win + Shift + S");
    keys->setStyleSheet("font-weight: 600;");
    v->addWidget(card("Новый снимок", "Затемняет экран и предлагает выбрать область. Работает в любой раскладке.", keys));

    // Снимки
    v->addWidget(heading("Снимки"));
    v->addWidget(card("Автоматически копировать в буфер обмена", "Новый снимок сразу можно вставить через Ctrl+V.",
                      toggle(Common::autoCopy(), Common::setAutoCopy)));
    v->addWidget(card("Автоматически копировать изменения", "После каждой правки в редакторе снимок в буфере обновляется.",
                      toggle(Common::autoCopyEdits(), Common::setAutoCopyEdits)));
    v->addWidget(card("Автоматически сохранять исходные снимки",
                      "Каждый снимок сохраняется в «Изображения/Снимки экрана».",
                      toggle(Common::autoSave(), Common::setAutoSave)));
    v->addWidget(card("Спрашивать о сохранении изменённых снимков", "Перед закрытием редактора, если были правки.",
                      toggle(Common::askSaveEdits(), Common::setAskSaveEdits)));
    v->addWidget(card("Несколько окон", "Открывать каждый новый снимок в отдельном окне.",
                      toggle(Common::multiWindow(), Common::setMultiWindow)));

    // Рамка
    auto *borderRow = new QWidget;
    auto *br = new QHBoxLayout(borderRow);
    br->setContentsMargins(0, 0, 0, 0);
    br->setSpacing(8);
    auto *color = new QComboBox;
    const QList<QPair<QString, QString>> colors = {{"Чёрный", "#1b1b1b"}, {"Серый", "#8a8a8a"}, {"Белый", "#ffffff"},
                                                   {"Красный", "#e81123"}, {"Синий", "#0078d4"}, {"Зелёный", "#16c60c"}};
    for (const auto &c : colors) {
        QPixmap pm(14, 14);
        pm.fill(QColor(c.second));
        color->addItem(QIcon(pm), c.first, c.second);
    }
    color->setCurrentIndex(qMax(0, color->findData(Common::borderColor().name())));
    connect(color, &QComboBox::currentIndexChanged, this,
            [color](int i) { Common::setBorderColor(QColor(color->itemData(i).toString())); });
    auto *width = new QComboBox;
    for (int px : {1, 2, 3, 4, 6, 8, 10, 14, 20}) width->addItem(QString("%1 пикс.").arg(px), px);
    width->setCurrentIndex(qMax(0, width->findData(Common::borderWidth())));
    connect(width, &QComboBox::currentIndexChanged, this,
            [width](int i) { Common::setBorderWidth(width->itemData(i).toInt()); });
    auto *borderToggle = toggle(Common::addBorder(), Common::setAddBorder);
    color->setEnabled(Common::addBorder());
    width->setEnabled(Common::addBorder());
    connect(borderToggle, &ToggleSwitch::toggled, color, &QWidget::setEnabled);
    connect(borderToggle, &ToggleSwitch::toggled, width, &QWidget::setEnabled);
    br->addWidget(color);
    br->addWidget(width);
    br->addWidget(borderToggle);
    v->addWidget(card("Рамка вокруг снимка", "Добавляет рамку выбранного цвета и толщины к каждому снимку.", borderRow));

    // Запись
    v->addWidget(heading("Запись экрана"));
    v->addWidget(card("Записывать микрофон", "Значение по умолчанию для новых записей.",
                      toggle(Common::recordMic(), Common::setRecordMic)));
    v->addWidget(card("Записывать звук компьютера", "Значение по умолчанию для новых записей.",
                      toggle(Common::recordSystem(), Common::setRecordSystem)));

    // Оформление
    v->addWidget(heading("Оформление"));
    auto *themes = new QWidget;
    auto *tl = new QHBoxLayout(themes);
    tl->setContentsMargins(0, 0, 0, 0);
    tl->setSpacing(14);
    auto *group = new QButtonGroup(this);
    const QStringList names = {"Как в системе", "Светлая", "Тёмная"};
    for (int i = 0; i < names.size(); ++i) {
        auto *rb = new QRadioButton(names[i]);
        rb->setChecked(Common::theme() == i);
        group->addButton(rb, i);
        tl->addWidget(rb);
    }
    connect(group, &QButtonGroup::idClicked, this, [](int id) {
        Common::setTheme(id);
        Style::apply();
    });
    v->addWidget(card("Тема программы", QString(), themes));

    // Папки
    v->addWidget(heading("Папки"));
    auto *openSnaps = new QPushButton("Открыть");
    connect(openSnaps, &QPushButton::clicked, this,
            [] { QDesktopServices::openUrl(QUrl::fromLocalFile(Common::snapshotsDir())); });
    v->addWidget(card("Снимки экрана", Common::snapshotsDir(), openSnaps));
    auto *openRecs = new QPushButton("Открыть");
    connect(openRecs, &QPushButton::clicked, this,
            [] { QDesktopServices::openUrl(QUrl::fromLocalFile(Common::recordingsDir())); });
    v->addWidget(card("Записи экрана", Common::recordingsDir(), openRecs));

    // О программе
    v->addWidget(heading("О программе"));
    auto *about = new QPushButton("Подробнее");
    connect(about, &QPushButton::clicked, this, [this] { showAboutNova(this); });
    v->addWidget(card("Nova Snip 1.3", "Бесплатная программа с открытым исходным кодом (лицензия MIT).\n"
                                  "Снимки и запись экрана для Linux Mint.", about));
    v->addStretch();
}

void showAboutNova(QWidget *parent) {
    QMessageBox box(parent);
    box.setWindowTitle("О программе");
    box.setIconPixmap(QApplication::windowIcon().pixmap(64, 64));
    box.setTextFormat(Qt::RichText);
    box.setText("<h2 style='margin:0'>Nova Snip</h2>Версия 1.3");
    box.setInformativeText(
        "Снимки и запись экрана для Linux Mint.<br><br>"
        "<b>Бесплатная программа с открытым исходным кодом.</b><br>"
        "Распространяется по лицензии MIT: её можно свободно использовать, "
        "изменять и передавать другим.<br><br>"
        "Win + Shift + S — новый снимок.<br>"
        "Снимки сохраняются в «Изображения/Снимки экрана»,<br>"
        "записи — в «Видео/Записи экрана».");
    box.setAttribute(Qt::WA_QuitOnClose, false);
    box.exec();
}
