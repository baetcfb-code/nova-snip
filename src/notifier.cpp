#include "notifier.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QVariantMap>

namespace {
const char *kService = "org.freedesktop.Notifications";
const char *kPath = "/org/freedesktop/Notifications";
const char *kIface = "org.freedesktop.Notifications";
}  // namespace

Notifier::Notifier(QObject *parent) : QObject(parent) {
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(kService, kPath, kIface, "ActionInvoked", this, SLOT(onAction(uint, QString)));
    bus.connect(kService, kPath, kIface, "NotificationClosed", this, SLOT(onClosed(uint, uint)));
}

Notifier::~Notifier() = default;

bool Notifier::show(const QString &title, const QString &body) {
    QDBusInterface iface(kService, kPath, kIface, QDBusConnection::sessionBus());
    if (!iface.isValid()) return false;

    QString icon = QDir::homePath() + "/.local/share/icons/hicolor/128x128/apps/nova-snip.png";
    if (!QFile::exists(icon)) icon = "applets-screenshooter";

    QVariantMap hints;
    hints["urgency"] = QVariant::fromValue<uchar>(1);
    // «default» — действие по щелчку на само уведомление.
    const QStringList actions = {"default", "Добавить пометки"};

    QDBusReply<uint> reply = iface.call("Notify", QString("Nova Snip"), uint(0), icon, title, body, actions, hints, int(6000));
    if (!reply.isValid()) return false;
    m_id = reply.value();
    m_onScreen = true;
    return true;
}

void Notifier::onAction(uint id, const QString &key) {
    if (id != m_id) return;
    if (key == "default" || key == "Добавить пометки") emit activated();
}

void Notifier::onClosed(uint id, uint reason) {
    if (id != m_id) return;
    m_onScreen = false;
    // reason 1 — истекло время: уведомление осталось в истории, щелчок по нему ещё сработает,
    // пока программа работает (а она ждёт, пока снимок лежит в буфере обмена).
    if (reason != 1) m_id = 0;
    emit finished();
}
