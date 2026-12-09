#pragma once

#include <QColor>
#include <QString>

// Оформление в духе Windows 11: светлая и тёмная тема.
namespace Style {

enum Theme { ThemeSystem = 0, ThemeLight = 1, ThemeDark = 2 };

// Применить тему из настроек ко всей программе (можно вызывать повторно).
void apply();
bool isDark();

QColor fg();        // основной цвет текста и иконок
QColor fgMuted();   // второстепенный текст
QColor accent();    // синий акцент
QColor accentFg();  // текст на акценте
QColor surface();   // фон окон

QString sheet();

}  // namespace Style
