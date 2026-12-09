#include <QApplication>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QTimer>

#include "app.h"
#include "style.h"

// Nova Snip — бесплатная программа с открытым исходным кодом (лицензия MIT).
// Запуск:
//   nova-snip           — главное окно
//   nova-snip --snip    — сразу выбрать область; после снимка уведомление в углу (Win+Shift+S)
//   nova-snip --record  — сразу выбрать область для записи видео
//   nova-snip --open F  — открыть картинку F в редакторе
//   nova-snip --settings — окно «Параметры»
int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    QApplication::setApplicationName("nova-snip");
    QApplication::setApplicationDisplayName("Nova Snip");
    QApplication::setDesktopFileName("nova-snip");
    QApplication::setStyle("Fusion");
    QApplication::setQuitOnLastWindowClosed(false);  // выход решает App::maybeQuit

    Style::apply();

    // Значок окон Nova Snip из PNG (у Qt здесь нет модуля для SVG).
    QIcon appIcon;
    for (int size : {16, 24, 32, 48, 64, 128, 256}) {
        const QString f = QDir::homePath() + QString("/.local/share/icons/hicolor/%1x%1/apps/nova-snip.png").arg(size);
        if (QFile::exists(f)) appIcon.addFile(f, QSize(size, size));
    }
    if (!appIcon.isNull()) QApplication::setWindowIcon(appIcon);

    App app;
    const QStringList args = a.arguments();
    const int openIdx = args.indexOf("--open");
    if (openIdx > 0 && openIdx + 1 < args.size()) {
        if (!app.openFile(args[openIdx + 1])) return 1;
    } else if (const int vi = args.indexOf("--video"); vi > 0 && vi + 1 < args.size()) {
        app.openVideo(args[vi + 1]);
    } else if (args.contains("--settings")) {
        QTimer::singleShot(0, &app, [&app] { app.showSettingsStandalone(); });
    } else if (args.contains("--snip"))
        QTimer::singleShot(0, &app, [&app] { app.capture(false, true); });
    else if (args.contains("--record"))
        QTimer::singleShot(0, &app, [&app] { app.capture(true); });
    else
        app.showMain();
    return a.exec();
}
