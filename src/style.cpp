#include "style.h"

#include <QApplication>
#include <QProcess>
#include <QWidget>

#include "common.h"

namespace {

bool g_dark = false;

struct Pal {
    const char *bg, *surface, *fg, *muted, *hover, *pressed, *checked, *checkedBorder, *border, *line,
        *canvas, *info, *infoBorder, *accent, *accentHover, *accentPressed, *accentFg, *seg, *segChecked,
        *disabled, *input, *card;
};

const Pal kLight = {"#f3f3f3", "#f9f9f9", "#1b1b1b", "#5f5f5f", "#ebebeb", "#e0e0e0", "#e6e6e6", "#d6d6d6",
                    "#dcdcdc", "#e5e5e5", "#ededed", "#f0f6fd", "#dbe7f5", "#005fb8", "#1a6fc0", "#00539f",
                    "#ffffff", "#ececec", "#ffffff", "#a0a0a0", "#fdfdfd", "#fbfbfb"};
const Pal kDark = {"#202020", "#2b2b2b", "#ffffff", "#c5c5c5", "#383838", "#323232", "#3a3a3a", "#484848",
                   "#3d3d3d", "#3a3a3a", "#1c1c1c", "#1f2a36", "#2c3d50", "#4cc2ff", "#47b1e8", "#42a1d2",
                   "#000000", "#1c1c1c", "#3a3a3a", "#6e6e6e", "#2d2d2d", "#2b2b2b"};

const Pal &pal() { return g_dark ? kDark : kLight; }

bool systemPrefersDark() {
    auto read = [](const QStringList &args) {
        QProcess p;
        p.start("gsettings", args);
        if (!p.waitForFinished(1500)) return QString();
        return QString::fromUtf8(p.readAllStandardOutput()).trimmed().toLower();
    };
    if (read({"get", "org.x.apps.portal", "color-scheme"}).contains("prefer-dark")) return true;
    if (read({"get", "org.gnome.desktop.interface", "color-scheme"}).contains("prefer-dark")) return true;
    return read({"get", "org.cinnamon.desktop.interface", "gtk-theme"}).contains("dark");
}

}  // namespace

namespace Style {

bool isDark() { return g_dark; }
QColor fg() { return QColor(pal().fg); }
QColor fgMuted() { return QColor(pal().muted); }
QColor accent() { return QColor(pal().accent); }
QColor accentFg() { return QColor(pal().accentFg); }
QColor surface() { return QColor(pal().surface); }

QString sheet() {
    const Pal &p = pal();
    QString s = R"(
QWidget { font-family: "Ubuntu", "Noto Sans", sans-serif; font-size: 10pt; color: @fg; }
QMainWindow, QWidget#main, QDialog { background: @surface; }
QWidget#toolbar { background: @surface; }
QFrame#hline { background: @line; border: none; }
QWidget#infobar { background: @info; border-bottom: 1px solid @infoBorder; }
QScrollArea#canvasArea, QScrollArea#canvasArea > QWidget > QWidget { background: @canvas; }
QScrollArea#settingsArea, QScrollArea#settingsArea > QWidget > QWidget { background: @bg; border: none; }
QLabel { background: transparent; }
QLabel#muted { color: @muted; font-size: 9pt; }
QLabel#h2 { font-size: 11pt; font-weight: 600; padding-top: 8px; }
QLabel#h1 { font-size: 18pt; font-weight: 600; }
QFrame#card { background: @card; border: 1px solid @border; border-radius: 6px; }

QToolButton { background: transparent; border: 1px solid transparent; border-radius: 4px; padding: 6px; color: @fg; }
QToolButton:hover { background: @hover; }
QToolButton:pressed { background: @pressed; color: @muted; }
QToolButton:checked { background: @checked; border: 1px solid @checkedBorder; }
QToolButton:checked:hover { background: @hover; }
QToolButton:disabled { color: @disabled; }
QToolButton[popupMode="1"] { padding-right: 16px; }
QToolButton::menu-button { border: none; width: 14px; }
QToolButton::menu-arrow { width: 8px; height: 8px; }
QToolButton[popupMode="2"]::menu-indicator { image: none; width: 0; }
QToolButton#dropdown { padding-right: 8px; }

QToolButton#accent { background: @accent; color: @accentFg; border: 1px solid @accent; font-weight: 600;
                     padding: 6px 14px 6px 10px; }
QToolButton#accent:hover { background: @accentHover; }
QToolButton#accent:pressed { background: @accentPressed; }

QWidget#seg { background: @seg; border-radius: 6px; }
QWidget#seg QToolButton { padding: 5px 10px; border-radius: 5px; }
QWidget#seg QToolButton:checked { background: @segChecked; border: 1px solid @border; }

QWidget#bar { background: @surface; border: 1px solid @border; border-radius: 8px; }
QWidget#bar QToolButton { padding: 7px; }
QWidget#recbar { background: @surface; border: 1px solid @border; border-radius: 8px; }
QLabel#rectime { font-size: 11pt; font-weight: 600; min-width: 52px; }
QLabel#recdot { color: #e81123; font-size: 12pt; }

QPushButton { background: @input; border: 1px solid @border; border-radius: 4px; padding: 5px 14px; color: @fg; }
QPushButton:hover { background: @hover; }
QPushButton:pressed { background: @pressed; color: @muted; }
QPushButton#accentBtn { background: @accent; color: @accentFg; border: 1px solid @accent; }
QPushButton#accentBtn:hover { background: @accentHover; }

QComboBox, QSpinBox { background: @input; border: 1px solid @border; border-radius: 4px; padding: 4px 8px; color: @fg; }
QComboBox QAbstractItemView { background: @surface; color: @fg; selection-background-color: @hover; selection-color: @fg; }
QRadioButton, QCheckBox { spacing: 8px; background: transparent; }

QMenu { background: @surface; color: @fg; border: 1px solid @border; border-radius: 8px; padding: 4px; }
QMenu::item { padding: 7px 28px 7px 12px; border-radius: 4px; }
QMenu::item:selected { background: @hover; }
QMenu::item:disabled { color: @disabled; }
QMenu::icon { padding-left: 8px; }
QMenu::indicator { width: 14px; height: 14px; left: 6px; }
QMenu::separator { height: 1px; background: @line; margin: 4px 6px; }
QWidget#options { background: @surface; }
QFrame#sep { background: @line; border: none; margin: 6px 6px; }
QToolTip { background: @surface; color: @fg; border: 1px solid @border; padding: 4px 6px; }
QSlider::groove:horizontal { height: 4px; background: @border; border-radius: 2px; }
QSlider::sub-page:horizontal { background: @accent; border-radius: 2px; }
QSlider::handle:horizontal { background: @accent; border: 3px solid @surface; width: 12px; height: 12px;
                             margin: -7px 0; border-radius: 9px; }
QLineEdit { background: @input; border: 1px solid @border; border-bottom: 2px solid @accent; border-radius: 4px; padding: 3px 6px; color: @fg; }
QMessageBox { background: @surface; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: @border; border-radius: 3px; min-height: 30px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal { background: @border; border-radius: 3px; min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
)";
    const QList<QPair<QString, const char *>> vars = {
        {"@checkedBorder", p.checkedBorder}, {"@accentHover", p.accentHover}, {"@accentPressed", p.accentPressed},
        {"@accentFg", p.accentFg},           {"@infoBorder", p.infoBorder},   {"@segChecked", p.segChecked},
        {"@surface", p.surface},             {"@pressed", p.pressed},         {"@checked", p.checked},
        {"@disabled", p.disabled},           {"@canvas", p.canvas},           {"@accent", p.accent},
        {"@border", p.border},               {"@hover", p.hover},             {"@muted", p.muted},
        {"@input", p.input},                 {"@info", p.info},               {"@line", p.line},
        {"@card", p.card},                   {"@seg", p.seg},                 {"@bg", p.bg},
        {"@fg", p.fg}};
    for (const auto &v : vars) s.replace(v.first, QString::fromLatin1(v.second));
    return s;
}

void apply() {
    const int theme = Common::theme();
    g_dark = theme == ThemeDark || (theme == ThemeSystem && systemPrefersDark());
    qApp->setStyleSheet(sheet());
    // Иконки рисуются цветом темы: перерисовываем все окна.
    for (QWidget *w : QApplication::topLevelWidgets()) w->update();
}

}  // namespace Style
