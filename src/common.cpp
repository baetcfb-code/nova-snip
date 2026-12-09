#include "common.h"

#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QPainter>
#include <QPixmap>
#include <QProcess>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>

// Xlib подключаем после Qt: его макросы (None, Bool, Status) мешают заголовкам Qt.
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

namespace {

QSettings &settings() {
    static QSettings s("nova-snip", "nova-snip");
    static bool migrated = false;
    if (!migrated) {
        migrated = true;
        // Переносим настройки из старой версии («Ножницы»).
        if (s.allKeys().isEmpty()) {
            QSettings old("nozhnitsy", "nozhnitsy");
            for (const QString &k : old.allKeys()) s.setValue(k, old.value(k));
            s.sync();
        }
    }
    return s;
}

QString userDir(const char *xdgName, QStandardPaths::StandardLocation fallback) {
    QProcess p;
    p.start("xdg-user-dir", {QString::fromLatin1(xdgName)});
    if (p.waitForFinished(2000)) {
        const QString out = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
        if (!out.isEmpty() && out != QDir::homePath()) return out;
    }
    return QStandardPaths::writableLocation(fallback);
}

// Чтение свойства окна X11. Возвращает данные (освобождать через XFree) или nullptr.
unsigned char *getProp(Display *d, Window w, const char *name, Atom type, unsigned long *count) {
    Atom atom = XInternAtom(d, name, True);
    *count = 0;
    if (atom == None) return nullptr;
    Atom actualType;
    int format;
    unsigned long after;
    unsigned char *data = nullptr;
    if (XGetWindowProperty(d, w, atom, 0, 4096, False, type, &actualType, &format, count, &after,
                           &data) != Success) {
        return nullptr;
    }
    if (!data || *count == 0) {
        if (data) XFree(data);
        *count = 0;
        return nullptr;
    }
    return data;
}

QString windowTitle(Display *d, Window w) {
    unsigned long n;
    Atom utf8 = XInternAtom(d, "UTF8_STRING", False);
    if (unsigned char *data = getProp(d, w, "_NET_WM_NAME", utf8, &n)) {
        QString t = QString::fromUtf8(reinterpret_cast<char *>(data), int(n));
        XFree(data);
        return t;
    }
    return QString();
}

}  // namespace

namespace Common {

QString snapshotsDir() {
    QString dir = userDir("PICTURES", QStandardPaths::PicturesLocation) + "/Снимки экрана";
    QDir().mkpath(dir);
    return dir;
}

QString recordingsDir() {
    QString dir = userDir("VIDEOS", QStandardPaths::MoviesLocation) + "/Записи экрана";
    QDir().mkpath(dir);
    return dir;
}

QString timestampPath(const QString &dir, const QString &prefix, const QString &ext) {
    const QString stamp = QDateTime::currentDateTime().toString("yyyy-MM-dd HHmmss");
    QString path = QString("%1/%2 %3.%4").arg(dir, prefix, stamp, ext);
    int n = 2;
    while (QFile::exists(path)) {
        path = QString("%1/%2 %3 (%4).%5").arg(dir, prefix, stamp).arg(n++).arg(ext);
    }
    return path;
}

QRect virtualGeometry() {
    QScreen *s = QGuiApplication::primaryScreen();
    return s ? s->virtualGeometry() : QRect(0, 0, 1920, 1080);
}

QImage grabScreen() {
    QScreen *s = QGuiApplication::primaryScreen();
    if (!s) return QImage();
    const QRect g = s->virtualGeometry();
    QImage img = s->grabWindow(0, g.x(), g.y(), g.width(), g.height()).toImage();
    img.setDevicePixelRatio(1.0);
    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QVector<XWin> visibleWindows() {
    QVector<XWin> result;
    Display *d = XOpenDisplay(nullptr);
    if (!d) return result;
    Window root = DefaultRootWindow(d);

    long currentDesktop = -1;
    unsigned long n;
    if (unsigned char *data = getProp(d, root, "_NET_CURRENT_DESKTOP", XA_CARDINAL, &n)) {
        currentDesktop = reinterpret_cast<long *>(data)[0];
        XFree(data);
    }

    unsigned char *listData = getProp(d, root, "_NET_CLIENT_LIST_STACKING", XA_WINDOW, &n);
    if (!listData) {
        XCloseDisplay(d);
        return result;
    }
    Window *wins = reinterpret_cast<Window *>(listData);
    const Atom hiddenAtom = XInternAtom(d, "_NET_WM_STATE_HIDDEN", False);

    // Список идёт снизу вверх, а нам нужно сверху вниз.
    for (long i = long(n) - 1; i >= 0; --i) {
        Window w = wins[i];
        XWindowAttributes wa;
        if (!XGetWindowAttributes(d, w, &wa) || wa.map_state != IsViewable) continue;

        unsigned long c;
        if (unsigned char *data = getProp(d, w, "_NET_WM_DESKTOP", XA_CARDINAL, &c)) {
            long desk = reinterpret_cast<long *>(data)[0];
            XFree(data);
            if (currentDesktop >= 0 && desk != currentDesktop && desk != 0xFFFFFFFF) continue;
        }
        bool hidden = false;
        if (unsigned char *data = getProp(d, w, "_NET_WM_STATE", XA_ATOM, &c)) {
            Atom *atoms = reinterpret_cast<Atom *>(data);
            for (unsigned long k = 0; k < c; ++k)
                if (atoms[k] == hiddenAtom) hidden = true;
            XFree(data);
        }
        if (hidden) continue;

        int x = 0, y = 0;
        Window child;
        XTranslateCoordinates(d, w, root, 0, 0, &x, &y, &child);
        QRect r(x, y, wa.width, wa.height);

        // Рамка, которую рисует оконный менеджер (заголовок окна и края).
        if (unsigned char *data = getProp(d, w, "_NET_FRAME_EXTENTS", XA_CARDINAL, &c)) {
            if (c >= 4) {
                long *e = reinterpret_cast<long *>(data);
                r.adjust(-int(e[0]), -int(e[2]), int(e[1]), int(e[3]));
            }
            XFree(data);
        }
        // Тень у окон GTK с собственным заголовком: её не снимаем.
        if (unsigned char *data = getProp(d, w, "_GTK_FRAME_EXTENTS", XA_CARDINAL, &c)) {
            if (c >= 4) {
                long *e = reinterpret_cast<long *>(data);
                r.adjust(int(e[0]), int(e[2]), -int(e[1]), -int(e[3]));
            }
            XFree(data);
        }
        if (r.width() < 2 || r.height() < 2) continue;
        result.push_back({r, windowTitle(d, w)});
    }
    XFree(listData);
    XCloseDisplay(d);
    return result;
}

bool autoCopy() { return settings().value("autoCopy", true).toBool(); }
void setAutoCopy(bool on) { settings().setValue("autoCopy", on); }
bool autoSave() { return settings().value("autoSave", true).toBool(); }
void setAutoSave(bool on) { settings().setValue("autoSave", on); }
int snipMode() { return settings().value("mode", ModeRect).toInt(); }
void setSnipMode(int mode) { settings().setValue("mode", mode); }
int delaySeconds() { return settings().value("delay", 0).toInt(); }
void setDelaySeconds(int sec) { settings().setValue("delay", sec); }
bool recordMic() { return settings().value("recordMic", false).toBool(); }
void setRecordMic(bool on) { settings().setValue("recordMic", on); }
bool recordSystem() { return settings().value("recordSystem", false).toBool(); }
void setRecordSystem(bool on) { settings().setValue("recordSystem", on); }

int theme() { return settings().value("theme", 0).toInt(); }
void setTheme(int t) { settings().setValue("theme", t); }
bool autoCopyEdits() { return settings().value("autoCopyEdits", true).toBool(); }
void setAutoCopyEdits(bool on) { settings().setValue("autoCopyEdits", on); }
bool askSaveEdits() { return settings().value("askSaveEdits", true).toBool(); }
void setAskSaveEdits(bool on) { settings().setValue("askSaveEdits", on); }
bool multiWindow() { return settings().value("multiWindow", false).toBool(); }
void setMultiWindow(bool on) { settings().setValue("multiWindow", on); }
bool addBorder() { return settings().value("addBorder", false).toBool(); }
void setAddBorder(bool on) { settings().setValue("addBorder", on); }
QColor borderColor() { return QColor(settings().value("borderColor", "#1b1b1b").toString()); }
void setBorderColor(const QColor &c) { settings().setValue("borderColor", c.name()); }
int borderWidth() { return settings().value("borderWidth", 2).toInt(); }
void setBorderWidth(int px) { settings().setValue("borderWidth", px); }

QImage withBorder(const QImage &img) {
    if (!addBorder() || img.isNull()) return img;
    const int w = qBound(1, borderWidth(), 20);
    QImage out(img.width() + 2 * w, img.height() + 2 * w, QImage::Format_ARGB32_Premultiplied);
    out.fill(borderColor());
    QPainter p(&out);
    p.drawImage(w, w, img);
    return out;
}

QString modeName(int mode) {
    switch (mode) {
    case ModeFree: return "Произвольная форма";
    case ModeWindow: return "Окно";
    case ModeFull: return "Весь экран";
    default: return "Прямоугольник";
    }
}

}  // namespace Common
